#include "actuators_task.h"

#include "app_state.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ssd1306.h"

static const char *TAG = "actuators_task";

#define OLED_I2C_ADDRESS 0x3C

#define LED1_R_PIN GPIO_NUM_13
#define LED1_G_PIN GPIO_NUM_14
#define LED1_B_PIN GPIO_NUM_16

#define LED2_R_PIN GPIO_NUM_17
#define LED2_G_PIN GPIO_NUM_18
#define LED2_B_PIN GPIO_NUM_19

#define OLED_SDA_PIN 21
#define OLED_SCL_PIN 22
#define OLED_WIDTH 128
#define OLED_HEIGHT 64

#define PWM_FREQ_HZ 5000
#define PWM_RESOLUTION LEDC_TIMER_8_BIT
#define EASE 0.04f
#define LOOP_PERIOD_MS 20
#define IDENTIFY_DURATION_MS 2000

typedef enum {
    CH_L1_R = LEDC_CHANNEL_0,
    CH_L1_G = LEDC_CHANNEL_1,
    CH_L1_B = LEDC_CHANNEL_2,
    CH_L2_R = LEDC_CHANNEL_3,
    CH_L2_G = LEDC_CHANNEL_4,
    CH_L2_B = LEDC_CHANNEL_5,
} led_channel_t;

typedef enum {
    ARROW_STRAIGHT,
    ARROW_TURN_LEFT,
    ARROW_TURN_RIGHT,
    ARROW_CLIMB,
    ARROW_UNKNOWN,
} arrow_state_t;

static void ledc_setup(void) {
    ledc_timer_config_t timer_cfg = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = PWM_RESOLUTION,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = PWM_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ledc_timer_config(&timer_cfg);

    const int pins[6] = {LED1_R_PIN, LED1_G_PIN, LED1_B_PIN,
                          LED2_R_PIN, LED2_G_PIN, LED2_B_PIN};
    for (int ch = 0; ch < 6; ch++) {
        ledc_channel_config_t ch_cfg = {
            .gpio_num = pins[ch],
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel = ch,
            .timer_sel = LEDC_TIMER_0,
            .duty = 0,
            .hpoint = 0,
        };
        ledc_channel_config(&ch_cfg);
    }
}

static void write_rgb(led_channel_t ch_r, led_channel_t ch_g, led_channel_t ch_b,
                       float r, float g, float b) {
    ledc_set_duty(LEDC_LOW_SPEED_MODE, ch_r, (uint32_t)(r * 255));
    ledc_update_duty(LEDC_LOW_SPEED_MODE, ch_r);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, ch_g, (uint32_t)(g * 255));
    ledc_update_duty(LEDC_LOW_SPEED_MODE, ch_g);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, ch_b, (uint32_t)(b * 255));
    ledc_update_duty(LEDC_LOW_SPEED_MODE, ch_b);
}

static bool s_oled_present = false;

static void draw_arrow(SSD1306_t *dev, arrow_state_t state) {
    if (!s_oled_present) {
        return;
    }

    ssd1306_clear_screen(dev, false);

    switch (state) {
        case ARROW_STRAIGHT:
            _ssd1306_line(dev, 64, 50, 64, 16, false);
            _ssd1306_line(dev, 64, 16, 46, 34, false);
            _ssd1306_line(dev, 64, 16, 82, 34, false);
            break;

        case ARROW_TURN_RIGHT:
            _ssd1306_line(dev, 20, 32, 86, 32, false);
            _ssd1306_line(dev, 86, 32, 68, 16, false);
            _ssd1306_line(dev, 86, 32, 68, 48, false);
            break;

        case ARROW_TURN_LEFT:
            _ssd1306_line(dev, 86, 32, 20, 32, false);
            _ssd1306_line(dev, 20, 32, 38, 16, false);
            _ssd1306_line(dev, 20, 32, 38, 48, false);
            break;

        case ARROW_CLIMB:
        default:
            _ssd1306_line(dev, 50, 50, 50, 20, false);
            _ssd1306_line(dev, 50, 20, 38, 34, false);
            _ssd1306_line(dev, 50, 20, 62, 34, false);
            _ssd1306_line(dev, 78, 50, 78, 20, false);
            _ssd1306_line(dev, 78, 20, 66, 34, false);
            _ssd1306_line(dev, 78, 20, 90, 34, false);
            break;
    }

    ssd1306_show_buffer(dev);
}

static void show_identify(SSD1306_t *dev) {
    if (s_oled_present) {
        ssd1306_clear_screen(dev, false);
        ssd1306_display_text_x3(dev, 2, "OI!", 3, false);
    }

    TickType_t start = xTaskGetTickCount();
    bool on = false;
    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(IDENTIFY_DURATION_MS)) {
        on = !on;
        write_rgb(CH_L1_R, CH_L1_G, CH_L1_B, on ? 1.0f : 0.0f, on ? 1.0f : 0.0f, on ? 1.0f : 0.0f);
        write_rgb(CH_L2_R, CH_L2_G, CH_L2_B, on ? 1.0f : 0.0f, 0.0f, 0.0f);
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

static void actuators_task(void *arg) {
    (void)arg;

    ledc_setup();

    SSD1306_t dev = {0};

    i2c_master_bus_config_t probe_bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = OLED_SDA_PIN,
        .scl_io_num = OLED_SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t probe_bus = NULL;
    if (i2c_new_master_bus(&probe_bus_cfg, &probe_bus) == ESP_OK) {
        for (int attempt = 0; attempt < 5 && !s_oled_present; attempt++) {
            if (i2c_master_probe(probe_bus, OLED_I2C_ADDRESS, 100) == ESP_OK) {
                s_oled_present = true;
            } else {
                vTaskDelay(pdMS_TO_TICKS(100));
            }
        }
        i2c_del_master_bus(probe_bus);
    }

    if (s_oled_present) {
        i2c_master_init(&dev, OLED_SDA_PIN, OLED_SCL_PIN, -1);
        ssd1306_init(&dev, OLED_WIDTH, OLED_HEIGHT);
        ESP_LOGI(TAG, "OLED encontrado em 0x%02X.", OLED_I2C_ADDRESS);
    } else {
        ESP_LOGW(TAG, "OLED nao respondeu em 0x%02X -- seguindo so com os LEDs.", OLED_I2C_ADDRESS);
    }

    arrow_state_t last_arrow = ARROW_UNKNOWN;
    robot_state_t latest_state = {0};
    float obs_left_level = 0.0f;
    float obs_right_level = 0.0f;
    float tilt_level = 0.0f;

    draw_arrow(&dev, ARROW_STRAIGHT);
    last_arrow = ARROW_STRAIGHT;

    for (;;) {
        robot_state_t received;
        if (xQueueReceive(g_state_queue, &received, pdMS_TO_TICKS(LOOP_PERIOD_MS)) == pdTRUE) {
            latest_state = received;
        }

        robot_command_t cmd;
        if (xQueueReceive(g_command_queue, &cmd, 0) == pdTRUE) {
            if (cmd == ROBOT_CMD_IDENTIFY) {
                show_identify(&dev);
                draw_arrow(&dev, last_arrow);
            }
        }

        arrow_state_t arrow;
        if (latest_state.obstacle_left_maneuver) {
            arrow = ARROW_TURN_RIGHT;
        } else if (latest_state.obstacle_right_maneuver) {
            arrow = ARROW_TURN_LEFT;
        } else if (latest_state.tilt_maneuver) {
            arrow = ARROW_CLIMB;
        } else {
            arrow = ARROW_STRAIGHT;
        }
        if (arrow != last_arrow) {
            draw_arrow(&dev, arrow);
            last_arrow = arrow;
        }

        obs_left_level = latest_state.obstacle_left ? 1.0f : 0.0f;
        obs_right_level = latest_state.obstacle_right ? 1.0f : 0.0f;
        tilt_level = latest_state.tilt ? 1.0f : 0.0f;

        float r1 = obs_left_level + tilt_level;
        float g1 = tilt_level * 0.6f;
        if (r1 > 1.0f) r1 = 1.0f;

        float r2 = obs_right_level + tilt_level;
        float g2 = tilt_level * 0.6f;
        if (r2 > 1.0f) r2 = 1.0f;

        write_rgb(CH_L1_R, CH_L1_G, CH_L1_B, r1, g1, 0.0f);
        write_rgb(CH_L2_R, CH_L2_G, CH_L2_B, r2, g2, 0.0f);
    }
}

void actuators_task_start(void) {
    xTaskCreate(actuators_task, "actuators_task", 8192, NULL, 5, NULL);
}
