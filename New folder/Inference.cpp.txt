/**
 * ESP32-S3 TFLite Inference — Vibration + Temperature Classification
 * Sensors : MPU6050 (I2C) + MAX6675 (SW-SPI)
 * RTOS    : FreeRTOS (dual-core)
 * Model   : 4-input → 4-class classifier (TFLite)
 *
 * Pin map
 * -------
 * I2C   SDA=4   SCL=5              (MPU6050)
 * SWSPI SCK=39  MISO=41  CS=16     (MAX6675, read-only)
 *
 * platformio.ini deps:
 *   electroniccats/MPU6050@^1.4.4
 *   adafruit/MAX6675 library@^1.1.2
 *   tanakamasayuki/TensorFlowLite_ESP32@^1.0.0
 */

#include <Arduino.h>
#include <Wire.h>
#include <MPU6050.h>
#include <max6675.h>

// TFLite
#include "tensorflow/lite/micro/all_ops_resolver.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/schema/schema_generated.h"
#include "tensorflow/lite/micro/micro_error_reporter.h"
#include "model.h"

// ─── Pin definitions ─────────────────────────────────────────────────────────
#define PIN_I2C_SDA 4
#define PIN_I2C_SCL 5
#define PIN_SCK_MAX6675 39
#define PIN_MISO_MAX6675 41
#define PIN_CS_MAX6675 16

// ─── Normalisasi input ────────────────────────────────────────────────────────
// !! SESUAIKAN dengan nilai min/max dataset training kamu !!
// Contoh defaults: accel ±2g, suhu 0–300°C
#define ACCEL_MIN -2.0f
#define ACCEL_MAX 2.0f
#define TEMP_MIN 0.0f
#define TEMP_MAX 300.0f

// ─── Label kelas (urutan harus sama dengan saat training) ────────────────────
const char *CLASS_LABELS[] = {
    "Normal",
    "Unbalance",
    "Bearing_Fault",
    "Overload"};
const int NUM_CLASSES = 4;

// ─── TFLite globals ───────────────────────────────────────────────────────────
constexpr int kTensorArenaSize = 16 * 1024; // naikkan ke 32KB jika error
alignas(16) static uint8_t tensor_arena[kTensorArenaSize];
static tflite::MicroErrorReporter micro_error_reporter;
static tflite::ErrorReporter *error_reporter = &micro_error_reporter;

static const tflite::Model *tfl_model = nullptr;
static tflite::AllOpsResolver resolver;
static tflite::MicroInterpreter *interpreter = nullptr;
static TfLiteTensor *input_tensor = nullptr;
static TfLiteTensor *output_tensor = nullptr;

// ─── Sensor objects ───────────────────────────────────────────────────────────
static MPU6050 mpu;
static MAX6675 thermocouple(PIN_SCK_MAX6675, PIN_CS_MAX6675, PIN_MISO_MAX6675);

// ─── Shared data (dilindungi mutex) ──────────────────────────────────────────
struct SensorData
{
    float ax, ay, az;  // satuan g
    float temperature; // satuan °C
    bool valid;
};

static SensorData g_sensor_data = {0, 0, 0, 0, false};
static SemaphoreHandle_t g_data_mutex = nullptr;

// ─── Task handles ─────────────────────────────────────────────────────────────
static TaskHandle_t task_sensor_handle = nullptr;
static TaskHandle_t task_inference_handle = nullptr;

// ─── Helper: normalize ke [0, 1] ─────────────────────────────────────────────
inline float normalize(float val, float mn, float mx)
{
    float n = (val - mn) / (mx - mn);
    return (n < 0.0f) ? 0.0f : (n > 1.0f ? 1.0f : n);
}

// ─── Helper: argmax ───────────────────────────────────────────────────────────
inline int argmax(const float *arr, int len)
{
    int idx = 0;
    for (int i = 1; i < len; i++)
    {
        if (arr[i] > arr[idx])
            idx = i;
    }
    return idx;
}

// ═════════════════════════════════════════════════════════════════════════════
// TASK 1 — Sensor Reading  (Core 0, period 100 ms = 10 Hz)
// Baca MPU6050 + MAX6675, simpan ke g_sensor_data
// ═════════════════════════════════════════════════════════════════════════════
void task_sensor(void *pvParameters)
{
    Serial.printf("[Sensor] Running on core %d\n", xPortGetCoreID());

    // Wire.begin di dalam task supaya I2C driver berjalan di core yang sama
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000); // 400 kHz fast-mode

    mpu.initialize();

    if (!mpu.testConnection())
    {
        Serial.println("[Sensor] ERROR: MPU6050 tidak terdeteksi! Cek kabel SDA/SCL.");
        vTaskDelete(nullptr);
        return;
    }
    mpu.setFullScaleAccelRange(MPU6050_ACCEL_FS_2); // ±2g
    Serial.println("[Sensor] MPU6050 OK");

    const TickType_t period = pdMS_TO_TICKS(100);
    TickType_t last_wake = xTaskGetTickCount();

    while (true)
    {
        // Baca MPU6050
        int16_t raw_ax, raw_ay, raw_az, raw_gx, raw_gy, raw_gz;
        mpu.getMotion6(&raw_ax, &raw_ay, &raw_az, &raw_gx, &raw_gy, &raw_gz);

        // Raw int16 → g  (±2g range → LSB sensitivity = 16384 LSB/g)
        float ax = raw_ax / 16384.0f;
        float ay = raw_ay / 16384.0f;
        float az = raw_az / 16384.0f;

        // Baca MAX6675 (SW-SPI, ~220 ms settling time sudah dihandle library)
        float temp = thermocouple.readCelsius();

        // Tulis ke shared struct
        if (xSemaphoreTake(g_data_mutex, pdMS_TO_TICKS(10)) == pdTRUE)
        {
            g_sensor_data = {ax, ay, az, temp, true};
            xSemaphoreGive(g_data_mutex);
        }

        Serial.printf("[Sensor] AX=%+6.3f  AY=%+6.3f  AZ=%+6.3f  T=%6.2f°C\n",
                      ax, ay, az, temp);

        vTaskDelayUntil(&last_wake, period);
    }
}

// ═════════════════════════════════════════════════════════════════════════════
// TASK 2 — TFLite Inference  (Core 1, period 500 ms = 2 Hz)
// ═════════════════════════════════════════════════════════════════════════════
void task_inference(void *pvParameters)
{
    Serial.printf("[Inference] Running on core %d\n", xPortGetCoreID());

    const TickType_t period = pdMS_TO_TICKS(500);
    TickType_t last_wake = xTaskGetTickCount();

    while (true)
    {
        // ── Ambil snapshot data sensor ─────────────────────────────────────────
        SensorData local;
        bool has_data = false;

        if (xSemaphoreTake(g_data_mutex, pdMS_TO_TICKS(50)) == pdTRUE)
        {
            if (g_sensor_data.valid)
            {
                local = g_sensor_data;
                has_data = true;
            }
            xSemaphoreGive(g_data_mutex);
        }

        if (!has_data)
        {
            Serial.println("[Inference] Menunggu data sensor...");
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }

        // ── Normalisasi → input tensor ─────────────────────────────────────────
        input_tensor->data.f[0] = normalize(local.ax, ACCEL_MIN, ACCEL_MAX);
        input_tensor->data.f[1] = normalize(local.ay, ACCEL_MIN, ACCEL_MAX);
        input_tensor->data.f[2] = normalize(local.az, ACCEL_MIN, ACCEL_MAX);
        input_tensor->data.f[3] = normalize(local.temperature, TEMP_MIN, TEMP_MAX);

        // ── Jalankan inference ─────────────────────────────────────────────────
        unsigned long t0 = micros();
        TfLiteStatus status = interpreter->Invoke();
        unsigned long t1 = micros();

        if (status != kTfLiteOk)
        {
            Serial.println("[Inference] ERROR: Invoke() gagal!");
            vTaskDelayUntil(&last_wake, period);
            continue;
        }

        // ── Baca output scores ─────────────────────────────────────────────────
        float scores[NUM_CLASSES];
        for (int i = 0; i < NUM_CLASSES; i++)
        {
            scores[i] = output_tensor->data.f[i];
        }
        int predicted = argmax(scores, NUM_CLASSES);

        // ── Print hasil ────────────────────────────────────────────────────────
        Serial.println();
        Serial.println("┌──────────────────────────────────────────────┐");
        Serial.printf("│  Raw Input: AX=%+.3f AY=%+.3f AZ=%+.3f T=%.1f°C\n",
                      local.ax, local.ay, local.az, local.temperature);
        Serial.println("│  ─────────────────────────────────────────── │");
        for (int i = 0; i < NUM_CLASSES; i++)
        {
            bool is_pred = (i == predicted);
            // Buat simple bar (20 char max)
            int bar_len = (int)(scores[i] * 20.0f);
            char bar[21];
            for (int b = 0; b < 20; b++)
                bar[b] = (b < bar_len) ? '#' : '-';
            bar[20] = '\0';
            Serial.printf("│  [%d] %-14s [%s] %.4f %s\n",
                          i, CLASS_LABELS[i], bar, scores[i],
                          is_pred ? "<< PREDICTED" : "");
        }
        Serial.println("│  ─────────────────────────────────────────── │");
        Serial.printf("│  Result : %s  (%.1f%% confident)\n",
                      CLASS_LABELS[predicted], scores[predicted] * 100.0f);
        Serial.printf("│  Time   : %lu µs\n", t1 - t0);
        Serial.println("└──────────────────────────────────────────────┘");
        Serial.println();

        vTaskDelayUntil(&last_wake, period);
    }
}

// ═════════════════════════════════════════════════════════════════════════════
// SETUP
// ═════════════════════════════════════════════════════════════════════════════
void setup()
{
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n╔══════════════════════════════════════════╗");
    Serial.println("║  ESP32-S3 Vibration+Temp Classifier     ║");
    Serial.println("╚══════════════════════════════════════════╝");

    // ── Init TFLite model ────────────────────────────────────────────────────
    tfl_model = tflite::GetModel(model);
    if (tfl_model->version() != TFLITE_SCHEMA_VERSION)
    {
        Serial.printf("[TFLite] ERROR: Schema version mismatch (%u vs %d)\n",
                      tfl_model->version(), TFLITE_SCHEMA_VERSION);
        while (1)
            ;
    }

    interpreter = new tflite::MicroInterpreter(
        tfl_model, resolver, tensor_arena, kTensorArenaSize, error_reporter);

    if (interpreter->AllocateTensors() != kTfLiteOk)
    {
        Serial.println("[TFLite] ERROR: AllocateTensors() gagal!");
        Serial.println("         → Naikkan kTensorArenaSize (coba 32*1024)");
        while (1)
            ;
    }

    input_tensor = interpreter->input(0);
    output_tensor = interpreter->output(0);

    Serial.printf("[TFLite] Input  tensor: [%d, %d] type=%d\n",
                  input_tensor->dims->data[0], input_tensor->dims->data[1],
                  input_tensor->type);
    Serial.printf("[TFLite] Output tensor: [%d, %d] type=%d\n",
                  output_tensor->dims->data[0], output_tensor->dims->data[1],
                  output_tensor->type);
    Serial.println("[TFLite] Model loaded OK!\n");

    // ── Buat mutex ───────────────────────────────────────────────────────────
    g_data_mutex = xSemaphoreCreateMutex();
    if (!g_data_mutex)
    {
        Serial.println("[Setup] ERROR: xSemaphoreCreateMutex() gagal!");
        while (1)
            ;
    }

    // ── Buat FreeRTOS tasks ───────────────────────────────────────────────────
    //  SensorTask   → Core 0, priority 2, stack 4KB
    xTaskCreatePinnedToCore(
        task_sensor, "SensorTask", 4096, nullptr, 2,
        &task_sensor_handle, 0);

    //  InferenceTask → Core 1, priority 1, stack 8KB (TFLite butuh lebih)
    xTaskCreatePinnedToCore(
        task_inference, "InferenceTask", 8192, nullptr, 1,
        &task_inference_handle, 1);

    Serial.println("[Setup] FreeRTOS tasks created. System running...\n");
}

// loop() tidak dipakai — dikembalikan ke idle FreeRTOS
void loop()
{
    vTaskDelay(portMAX_DELAY);
}