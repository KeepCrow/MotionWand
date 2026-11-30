#include <Arduino.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>

static const uint8_t MPU6050_SDA = 2;
static const uint8_t MPU6050_SCL = 1;

constexpr uint16_t SAMPLE_INTERVAL_US = 10000u;
constexpr float THRESHOLD_GZ_BUTTONA = 3.0f;
constexpr float ACCEL_MAX_G = 9.8f;

constexpr uint16_t CALIBRATION_WINDOW_SIZE = 100u;
constexpr uint32_t CALIBRATION_TIMEOUT_US = 30000000u;
constexpr float GYRO_BIAS_LIMIT_RAD_S = 0.7f; /* 数据手册的零偏上限 */
constexpr float GYRO_VARIANCE_LIMIT = 0.0f;

enum class CalibrationState
{
    CALIBRATING,
    FAILED,
    READY
};

struct GamepadIntent
{
    int16_t stickX, stickY;
    bool buttonA;
};

struct GyroBias
{
    float x, y, z;
};
GyroBias bias = {0};

/* 棍子的动作参数 */
struct WandMotion
{
    float forwardAccel; /* 向前移动加速度 */
    float rightAccel;   /* 向右移动加速度 */
    float upAccel;      /* 向上移动加速度 */
    float yawRate;      /* 水平挥砍角速度 */
    float pitchRate;    /* 垂直劈砍角速度 */
    float rollRate;     /* 手腕旋转角速度 */
};

Adafruit_MPU6050 mpu;
GamepadIntent intent = {0};
uint32_t next_timestamp_us;
uint32_t cur_timestamp_us;

int16_t scaleToStickAxis(float accel);
void calc_gyro_boot_bias_1s(void);
void transformToWandFrame(const sensors_event_t &accel, const sensors_event_t &sensor, const GyroBias &bias, WandMotion &outMotion);
void updateIntent(const sensors_event_t &a, const sensors_event_t &g, GamepadIntent &out);
void updateStateLED(CalibrationState state, uint32_t cur_timestamp_us);

void setup()
{
    Serial.begin(115200);
    delay(1000);

    Wire.begin(MPU6050_SDA, MPU6050_SCL);
    if (!mpu.begin())
    {
        Serial.println("Cannot find MPU6050, please check the wire!");
        while (true)
        {
            delay(10);
        }
    }
    Serial.println("MPU6050 is ready.");

    Serial.println("Start to calculate gyro bias, wait for 1s please...");
    calc_gyro_boot_bias_1s();
    Serial.println("Calculating gyro bias done!");

    next_timestamp_us = micros();
}

void loop()
{
    cur_timestamp_us = micros();

    if ((int32_t)(cur_timestamp_us - next_timestamp_us) >= 0)
    {
        sensors_event_t a, g, temp;
        mpu.getEvent(&a, &g, &temp);

        updateIntent(a, g, intent);
        Serial.printf("> stick_x: %d, stick_y: %d, btn_a: %d\n", intent.stickX, intent.stickY, intent.buttonA ? 1000 : 0);

        while ((int32_t)(cur_timestamp_us - next_timestamp_us) >= 0)
        {
            next_timestamp_us += SAMPLE_INTERVAL_US;
        }
    }
}

int16_t scaleToStickAxis(float accel)
{
    float normalized = accel / ACCEL_MAX_G;
    int32_t raw = (int32_t)(normalized * 32767.0f);
    return (int16_t)constrain(raw, -32767, 32767);
}

void calc_gyro_boot_bias_1s(void)
{
    for (int i = 0; i < 100; i++)
    {
        sensors_event_t a, g, temp;
        mpu.getEvent(&a, &g, &temp);

        bias.x += g.gyro.x;
        bias.y += g.gyro.y;
        bias.z += g.gyro.z;

        delay(10);
    }

    bias.x /= 100;
    bias.y /= 100;
    bias.z /= 100;

    Serial.printf("> bias_x: %f, bias_y: %f, bias_z: %f\n", bias.x, bias.y, bias.z);
}

void updateIntent(const sensors_event_t &a, const sensors_event_t &g, GamepadIntent &out)
{
    out.stickX = scaleToStickAxis(a.acceleration.x);
    out.stickY = scaleToStickAxis(a.acceleration.y);
    out.buttonA = (g.gyro.z - bias.z) >= THRESHOLD_GZ_BUTTONA;
}
