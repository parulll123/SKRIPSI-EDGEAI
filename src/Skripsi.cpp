/**
 * ============================================================
 *  Industrial IoT – ESP32-S3  |  INFERENSI K-MEANS + MODBUS TCP
 * ============================================================
 *  Hardware  : W5500, MAX6675, MPU6050
 *
 *  MODE INI  : Akuisisi data via Modbus TCP (eModbus + W5500).
 *              Output hasil inferensi dikirim ke Modbus Holding
 *              Registers, dapat dibaca client (SCADA / Python).
 *
 *  Register Map (FC03 Read Holding Registers):
 *    REG 0  – TEMPERATURE    °C × 10 (int16 bits di uint16)
 *    REG 1  – VRMS           mm/s × 1000 (int16 bits di uint16)
 *    REG 2  – CLUSTER        index K-means (0 / 1)
 *    REG 3  – DIST_INT       bagian integer dist × 10000
 *    REG 4  – ANOMALY        0=normal, 1=anomali
 *    REG 5  – STATUS_SYSTEM  bitfield STATUS_*
 *    REG 6  – ERROR_CODE     bitfield ERR_*
 *    REG 7  – CONN_FLAG      1=Ethernet/Modbus aktif
 *    REG 8  – RESERVED
 *    REG 9  – RESERVED
 *
 *  ┌─────────────────────────────────────────────────────┐
 *  │  MULTI-SPI ARCHITECTURE (2 independent SPI buses)   │
 *  ├──────────────┬───────────────────────────────────────┤
 *  │  Bus         │  Device   SCK  MOSI MISO  CS          │
 *  ├──────────────┼───────────────────────────────────────┤
 *  │  SPI2(FSPI)  │  W5500    12   11   13    17          │
 *  │  SW-SPI      │  MAX6675  39   --   41    16          │
 *  │  I2C         │  MPU6050  SCL=5     SDA=4             │
 *  └──────────────┴───────────────────────────────────────┘
 *
 * ============================================================
 */

// ─────────────────────────────────────────────────────────────
//  INCLUDES
// ─────────────────────────────────────────────────────────────
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <math.h>
#include <max6675.h>

// Ethernet / Modbus TCP
#include <Ethernet.h>
#include "ModbusServerEthernet.h"

// FreeRTOS
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>

// ─────────────────────────────────────────────────────────────
//  PIN DEFINITIONS
// ─────────────────────────────────────────────────────────────
#define PIN_I2C_SDA      4
#define PIN_I2C_SCL      5

// SPI2 (FSPI) ── W5500 Ethernet
#define PIN_SCK_W5500   12
#define PIN_MOSI_W5500  11
#define PIN_MISO_W5500  13
#define PIN_CS_W5500    17
#define PIN_RST_W5500   18

// SW-SPI ── MAX6675
#define PIN_SCK_MAX6675  39
#define PIN_MISO_MAX6675 41
#define PIN_CS_MAX6675   16

// Output fisik anomali (LED/relay). -1 = nonaktif.
#define ANOMALY_OUT_PIN  21

// ─────────────────────────────────────────────────────────────
//  NETWORK CONFIG
// ─────────────────────────────────────────────────────────────
static const byte      MAC_ADDR[]  = { 0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0x01 };
static const IPAddress STATIC_IP   (192, 168,   1,  50);
static const IPAddress GATEWAY     (192, 168,   1,   1);
static const IPAddress SUBNET      (255, 255, 255,   0);
static const IPAddress DNS_SERVER  (  8,   8,   8,   8);
static const uint16_t  MODBUS_PORT = 502;

// ─────────────────────────────────────────────────────────────
//  HOLDING REGISTER MAP
// ─────────────────────────────────────────────────────────────
#define REG_TEMPERATURE     0   // °C   × 10, int16 bits di uint16
#define REG_VRMS            1   // mm/s × 1000, int16 bits di uint16
#define REG_CLUSTER         2   // index K-means
#define REG_DIST_INT        3   // dist × 10000 (integer)
#define REG_ANOMALY         4   // 0=normal, 1=anomali
#define REG_STATUS_SYSTEM   5
#define REG_ERROR_CODE      6
#define REG_CONN_FLAG       7
#define REG_RESERVED_8      8
#define REG_RESERVED_9      9
#define HOLDING_REG_SIZE    10

// Status bits (REG_STATUS_SYSTEM)
#define STATUS_SENSOR_OK    0x0001
#define STATUS_ETH_OK       0x0004
#define STATUS_MODBUS_OK    0x0008

// Error bits (REG_ERROR_CODE)
#define ERR_NONE            0x0000
#define ERR_MAX6675_FAIL    0x0001
#define ERR_MPU6050_FAIL    0x0002
#define ERR_ETH_FAIL        0x0008

// ─────────────────────────────────────────────────────────────
//  MODEL K-MEANS
// ─────────────────────────────────────────────────────────────
#define KM_K 2
const float KM_THRESHOLD = 3.5924f;
const float KM_MEAN[2]   = {30.885503f, 1.080947f};
const float KM_STD[2]    = {2.000000f,  0.074931f};
const float KM_CENTROIDS[KM_K][2] = {
  { 0.057026f, -0.015949f},
  {-0.191410f,  0.053533f},
};

// Debounce anomali
const int ANOMALY_PERSIST = 10;
int  anomalyCounter = 0;
bool alarmState     = false;

// ─────────────────────────────────────────────────────────────
//  PARAMETER SENSOR / PIPELINE
// ─────────────────────────────────────────────────────────────
const uint8_t MPU_ADDR        = 0x68;
const float   ACCEL_LSB_PER_G = 16384.0f;
const float   G_MS2           = 9.80665f;

const int16_t AX_OFFSET = 1588;
const int16_t AY_OFFSET = -450;
const int16_t AZ_OFFSET = 3777;
const int16_t GX_OFFSET = 18;
const int16_t GY_OFFSET = -3;
const int16_t GZ_OFFSET = 33;

const float OFFSET_C = 0.00f;
const float ALPHA    = 0.10f;

const float HPF_CUTOFF_ACCEL_HZ = 0.5f;
const float HPF_CUTOFF_VEL_HZ   = 1.0f;
const int   RMS_WINDOW          = 64;

const unsigned long VIB_INTERVAL_MS  = 100;   // 10 Hz
const unsigned long TEMP_SAMPLE_MS   = 250;
const int           TEMP_AVG_SAMPLES = 5;

// ─────────────────────────────────────────────────────────────
//  SPI BUS INSTANCES
//
//  SPI2_HOST (FSPI) → W5500 Ethernet
//  MAX6675 menggunakan bit-bang library; tidak pakai SPIClass.
// ─────────────────────────────────────────────────────────────
SPIClass spi_eth(FSPI);   // W5500

// ─────────────────────────────────────────────────────────────
//  SENSOR / SERVER OBJECTS
// ─────────────────────────────────────────────────────────────
MAX6675              thermocouple(PIN_SCK_MAX6675, PIN_CS_MAX6675, PIN_MISO_MAX6675);
ModbusServerEthernet MBserver;

// ─────────────────────────────────────────────────────────────
//  SHARED HOLDING REGISTERS
// ─────────────────────────────────────────────────────────────
volatile uint16_t holding_reg[HOLDING_REG_SIZE] = {0};

// ─────────────────────────────────────────────────────────────
//  SEMAPHORES
// ─────────────────────────────────────────────────────────────
SemaphoreHandle_t xRegMutex    = nullptr;  // holding_reg[]
SemaphoreHandle_t xSpiEthMutex = nullptr;  // spi_eth / W5500
SemaphoreHandle_t xSpiMaxMutex = nullptr;  // bit-bang / MAX6675

// ─────────────────────────────────────────────────────────────
//  TASK HANDLES
// ─────────────────────────────────────────────────────────────
TaskHandle_t hTaskSensor   = nullptr;
TaskHandle_t hTaskModbus   = nullptr;
TaskHandle_t hTaskEthernet = nullptr;

// ─────────────────────────────────────────────────────────────
//  STATE PIPELINE
// ─────────────────────────────────────────────────────────────
float rawTemp = NAN, calibratedTemp = NAN, stableTemp = NAN;
float tempAccum = 0; int tempCount = 0;
unsigned long lastTempSample = 0;

float hpfAlphaAccel = 0.0f, hpfAlphaVel = 0.0f;

float axRawPrev=0,ayRawPrev=0,azRawPrev=0;
float axHpPrev=0, ayHpPrev=0, azHpPrev=0;
float vx=0,vy=0,vz=0;
float vxRawPrev=0,vyRawPrev=0,vzRawPrev=0;
float vxHpPrev=0, vyHpPrev=0, vzHpPrev=0;
float vtotSq[RMS_WINDOW];
int   vtotIdx=0; bool vtotFull=false;

unsigned long lastMicros = 0;

// ─────────────────────────────────────────────────────────────
//  HELPERS – MPU6050 (raw I2C)
// ─────────────────────────────────────────────────────────────
void mpuWrite(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(reg); Wire.write(val);
    Wire.endTransmission();
}
void mpuWriteOffset(uint8_t regH, int16_t val) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(regH);
    Wire.write((val >> 8) & 0xFF);
    Wire.write(val & 0xFF);
    Wire.endTransmission();
}
bool mpuReadAccel(float &gx, float &gy, float &gz) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x3B);
    if (Wire.endTransmission(false) != 0) return false;
    Wire.requestFrom((int)MPU_ADDR, 6, (int)true);
    if (Wire.available() < 6) return false;
    int16_t rx = (Wire.read() << 8) | Wire.read();
    int16_t ry = (Wire.read() << 8) | Wire.read();
    int16_t rz = (Wire.read() << 8) | Wire.read();
    gx = rx / ACCEL_LSB_PER_G;
    gy = ry / ACCEL_LSB_PER_G;
    gz = rz / ACCEL_LSB_PER_G;
    return true;
}

// ─────────────────────────────────────────────────────────────
//  HELPER – High-Pass Filter
// ─────────────────────────────────────────────────────────────
inline float hpf(float x, float &xPrev, float &yPrev, float alpha) {
    float y = alpha * (yPrev + x - xPrev);
    xPrev = x; yPrev = y; return y;
}

// ─────────────────────────────────────────────────────────────
//  HELPER – K-Means Classifier
// ─────────────────────────────────────────────────────────────
int kmClassify(float stable_c, float v_rms, float* outDist) {
    float x0 = (stable_c - KM_MEAN[0]) / KM_STD[0];
    float x1 = (v_rms    - KM_MEAN[1]) / KM_STD[1];
    int   best = 0; float bestDist = 1e30f;
    for (int k = 0; k < KM_K; k++) {
        float d0 = x0 - KM_CENTROIDS[k][0];
        float d1 = x1 - KM_CENTROIDS[k][1];
        float d  = sqrtf(d0*d0 + d1*d1);
        if (d < bestDist) { bestDist = d; best = k; }
    }
    *outDist = bestDist;
    return best;
}

// ─────────────────────────────────────────────────────────────
//  HELPER – Baca Suhu MAX6675 (dengan averaging)
// ─────────────────────────────────────────────────────────────
void readTempSample() {
    xSemaphoreTake(xSpiMaxMutex, portMAX_DELAY);
    float t = thermocouple.readCelsius();
    xSemaphoreGive(xSpiMaxMutex);

    if (!isnan(t) && t >= 0 && t <= 1024) { tempAccum += t; tempCount++; }
    if (tempCount >= TEMP_AVG_SAMPLES) {
        rawTemp        = tempAccum / tempCount;
        calibratedTemp = rawTemp + OFFSET_C;
        if (isnan(stableTemp)) stableTemp = calibratedTemp;
        else stableTemp = ALPHA * calibratedTemp + (1.0f - ALPHA) * stableTemp;
        tempAccum = 0; tempCount = 0;
    }
}

// ─────────────────────────────────────────────────────────────
//  MODBUS HANDLER – FC03 Read Holding Registers
//
//  Dipanggil oleh internal task eModbus (thread-nya sendiri).
//  Harus re-entrant; akses holding_reg[] di bawah xRegMutex.
// ─────────────────────────────────────────────────────────────
ModbusMessage FC03_ReadHoldingRegisters(ModbusMessage request) {
    ModbusMessage response;
    uint16_t addr  = 0;
    uint16_t words = 0;

    request.get(2, addr);    // PDU bytes 2-3: starting address
    request.get(4, words);   // PDU bytes 4-5: quantity of registers

    if (words == 0 || (addr + words) > HOLDING_REG_SIZE) {
        response.setError(request.getServerID(),
                          request.getFunctionCode(),
                          ILLEGAL_DATA_ADDRESS);
        return response;
    }

    // Response header: [serverID | FC | byteCount]
    response.add(request.getServerID(),
                 request.getFunctionCode(),
                 (uint8_t)(words * 2));

    if (xSemaphoreTake(xRegMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        for (uint16_t i = 0; i < words; i++) {
            response.add(holding_reg[addr + i]);
        }
        xSemaphoreGive(xRegMutex);
    } else {
        response.setError(request.getServerID(),
                          request.getFunctionCode(),
                          SERVER_DEVICE_BUSY);
    }
    return response;
}

// ═════════════════════════════════════════════════════════════
//  TASK 1 – SENSOR + INFERENSI  (Core 1, Priority 3)
//
//  MAX6675  → bit-bang SW-SPI, xSpiMaxMutex
//  MPU6050  → I2C (Wire)
//  Output   → holding_reg[], xRegMutex
//  Period   → 100 ms (10 Hz)
// ═════════════════════════════════════════════════════════════
void task_sensor(void* pvParam) {
    Serial.println("[SENSOR] Task started.");

    // Hitung koefisien HPF
    float dt0 = VIB_INTERVAL_MS / 1000.0f;
    { float rc = 1.0f / (2.0f * PI * HPF_CUTOFF_ACCEL_HZ); hpfAlphaAccel = rc / (rc + dt0); }
    { float rc = 1.0f / (2.0f * PI * HPF_CUTOFF_VEL_HZ);   hpfAlphaVel   = rc / (rc + dt0); }

    // Init MPU6050 via raw I2C
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);
    mpuWrite(0x6B, 0x00); mpuWrite(0x1C, 0x00);
    mpuWrite(0x1B, 0x00); mpuWrite(0x1A, 0x05);
    vTaskDelay(pdMS_TO_TICKS(100));
    mpuWriteOffset(0x06, AX_OFFSET); mpuWriteOffset(0x08, AY_OFFSET); mpuWriteOffset(0x0A, AZ_OFFSET);
    mpuWriteOffset(0x13, GX_OFFSET); mpuWriteOffset(0x15, GY_OFFSET); mpuWriteOffset(0x17, GZ_OFFSET);
    vTaskDelay(pdMS_TO_TICKS(100));
    memset(vtotSq, 0, sizeof(vtotSq));
    Serial.println("[SENSOR] MPU6050 + MAX6675 ready.");

    lastMicros = micros();
    TickType_t xLastWake = xTaskGetTickCount();

    for (;;) {
        unsigned long now = millis();
        uint16_t err = ERR_NONE, stat = 0;

        // --- Suhu ---
        if (now - lastTempSample >= TEMP_SAMPLE_MS) {
            lastTempSample = now;
            readTempSample();
        }

        // --- Getaran ---
        float gx, gy, gz;
        if (mpuReadAccel(gx, gy, gz)) {
            stat |= STATUS_SENSOR_OK;
        } else {
            err |= ERR_MPU6050_FAIL;
            vTaskDelayUntil(&xLastWake, pdMS_TO_TICKS(VIB_INTERVAL_MS));
            continue;
        }

        unsigned long mnow = micros();
        float dt = (mnow - lastMicros) / 1e6f;
        lastMicros = mnow;
        if (dt <= 0 || dt > 1.0f) dt = VIB_INTERVAL_MS / 1000.0f;

        float axR = gx*G_MS2, ayR = gy*G_MS2, azR = gz*G_MS2;
        float axAC = hpf(axR, axRawPrev, axHpPrev, hpfAlphaAccel);
        float ayAC = hpf(ayR, ayRawPrev, ayHpPrev, hpfAlphaAccel);
        float azAC = hpf(azR, azRawPrev, azHpPrev, hpfAlphaAccel);

        vx += axAC*dt; vy += ayAC*dt; vz += azAC*dt;
        float vxf = hpf(vx, vxRawPrev, vxHpPrev, hpfAlphaVel);
        float vyf = hpf(vy, vyRawPrev, vyHpPrev, hpfAlphaVel);
        float vzf = hpf(vz, vzRawPrev, vzHpPrev, hpfAlphaVel);

        float vxmm = vxf*1000.0f, vymm = vyf*1000.0f, vzmm = vzf*1000.0f;
        float vtot = sqrtf(vxmm*vxmm + vymm*vymm + vzmm*vzmm);

        vtotSq[vtotIdx] = vtot*vtot;
        vtotIdx = (vtotIdx + 1) % RMS_WINDOW;
        if (vtotIdx == 0) vtotFull = true;
        int n = vtotFull ? RMS_WINDOW : vtotIdx;
        float s = 0; for (int i=0;i<n;i++) s += vtotSq[i];
        float meanSq = s/n; if (meanSq < 0) meanSq = 0;
        float vrms = sqrtf(meanSq);

        if (isnan(stableTemp)) {
            vTaskDelayUntil(&xLastWake, pdMS_TO_TICKS(VIB_INTERVAL_MS));
            continue;
        }

        // --- INFERENSI K-means ---
        float dist;
        int   cluster = kmClassify(stableTemp, vrms, &dist);
        bool  over    = (dist > KM_THRESHOLD);
        anomalyCounter = over ? (anomalyCounter + 1) : 0;
        bool alarm     = (anomalyCounter >= ANOMALY_PERSIST);

        if (ANOMALY_OUT_PIN >= 0) digitalWrite(ANOMALY_OUT_PIN, alarm ? HIGH : LOW);
        if (alarm != alarmState) {
            alarmState = alarm;
            Serial.println(alarm ? "[INFER] >>> ANOMALI <<<" : "[INFER] kembali NORMAL");
        }

        // --- Tulis hasil ke Holding Registers ---
        // vrms disimpan dalam mm/s × 1000 sebagai int16
        if (xSemaphoreTake(xRegMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            holding_reg[REG_TEMPERATURE]   = (uint16_t)(int16_t)(stableTemp * 10.0f);
            holding_reg[REG_VRMS]          = (uint16_t)(int16_t)(vrms * 1000.0f);
            holding_reg[REG_CLUSTER]       = (uint16_t)cluster;
            holding_reg[REG_DIST_INT]      = (uint16_t)(uint32_t)(dist * 10000.0f);
            holding_reg[REG_ANOMALY]       = alarm ? 1u : 0u;
            holding_reg[REG_STATUS_SYSTEM] = (holding_reg[REG_STATUS_SYSTEM] & ~STATUS_SENSOR_OK) | stat;
            holding_reg[REG_ERROR_CODE]   |= err;
            xSemaphoreGive(xRegMutex);
        }

        Serial.printf("[SENSOR] T=%.2f°C  Vrms=%.3fmm/s  Cluster=%d  Dist=%.4f  Alarm=%d\n",
                      stableTemp, vrms, cluster, dist, alarm ? 1 : 0);

        vTaskDelayUntil(&xLastWake, pdMS_TO_TICKS(VIB_INTERVAL_MS));
    }
}

// ═════════════════════════════════════════════════════════════
//  TASK 2 – MODBUS SERVER  (Core 0, Priority 3)
//
//  Menunggu Ethernet link, mendaftarkan FC03 worker, memanggil start().
//  eModbus menangani semua TCP secara internal (background task-nya).
//  Task ini suspend setelah server berjalan.
// ═════════════════════════════════════════════════════════════
void task_modbus(void* pvParam) {
    Serial.println("[MODBUS] Waiting for Ethernet...");

    while (holding_reg[REG_CONN_FLAG] == 0) {
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    MBserver.registerWorker(1, READ_HOLD_REGISTER, &FC03_ReadHoldingRegisters);

    if (MBserver.start(MODBUS_PORT, 4, 5000)) {
        Serial.printf("[MODBUS] Server aktif di %s:%u\n",
                      Ethernet.localIP().toString().c_str(), MODBUS_PORT);
        if (xSemaphoreTake(xRegMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            holding_reg[REG_STATUS_SYSTEM] |= STATUS_MODBUS_OK;
            xSemaphoreGive(xRegMutex);
        }
    } else {
        Serial.println("[MODBUS] ERROR: start() gagal!");
    }

    // eModbus menangani semua TCP di background task-nya.
    vTaskSuspend(nullptr);
}

// ═════════════════════════════════════════════════════════════
//  TASK 3 – ETHERNET MONITOR  (Core 0, Priority 4)
//
//  W5500 pada spi_eth (SPI2 / FSPI), dilindungi xSpiEthMutex.
//  Static IP 192.168.1.50. Auto-reconnect saat link putus.
//  Set REG_CONN_FLAG=1 untuk memberi sinyal task_modbus.
// ═════════════════════════════════════════════════════════════
void task_ethernet(void* pvParam) {
    Serial.println("[ETH] Task started.");

    // Hardware reset W5500
    pinMode(PIN_RST_W5500, OUTPUT);
    digitalWrite(PIN_RST_W5500, LOW);
    vTaskDelay(pdMS_TO_TICKS(200));
    digitalWrite(PIN_RST_W5500, HIGH);
    vTaskDelay(pdMS_TO_TICKS(500));

    // Inisialisasi SPI2 dan arahkan Ethernet library ke CS W5500
    spi_eth.begin(PIN_SCK_W5500, PIN_MISO_W5500, PIN_MOSI_W5500, PIN_CS_W5500);
    Ethernet.init(PIN_CS_W5500);

    // Lambda koneksi (dipakai ulang untuk connect awal + auto-reconnect)
    auto eth_connect = [&]() -> bool {
        xSemaphoreTake(xSpiEthMutex, portMAX_DELAY);
        Ethernet.begin(const_cast<byte*>(MAC_ADDR),
                       STATIC_IP, DNS_SERVER, GATEWAY, SUBNET);
        xSemaphoreGive(xSpiEthMutex);

        vTaskDelay(pdMS_TO_TICKS(1000));   // waktu PHY link-up

        if (Ethernet.hardwareStatus() == EthernetNoHardware) {
            Serial.println("[ETH] W5500 tidak terdeteksi! Cek kabel SPI2.");
            return false;
        }
        if (Ethernet.linkStatus() == LinkOFF) {
            Serial.println("[ETH] Kabel tidak terhubung / link DOWN.");
            return false;
        }
        Serial.printf("[ETH] Link UP  IP: %s\n",
                      Ethernet.localIP().toString().c_str());
        return true;
    };

    // Koneksi awal – retry terus sampai berhasil
    while (!eth_connect()) {
        Serial.println("[ETH] Retry dalam 5 detik...");
        vTaskDelay(pdMS_TO_TICKS(5000));
    }

    if (xSemaphoreTake(xRegMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        holding_reg[REG_STATUS_SYSTEM] |= STATUS_ETH_OK;
        holding_reg[REG_CONN_FLAG]      = 1;
        xSemaphoreGive(xRegMutex);
    }

    TickType_t xLastWake = xTaskGetTickCount();

    for (;;) {
        xSemaphoreTake(xSpiEthMutex, portMAX_DELAY);
        Ethernet.maintain();
        EthernetLinkStatus link = Ethernet.linkStatus();
        xSemaphoreGive(xSpiEthMutex);

        if (link == LinkOFF) {
            Serial.println("[ETH] Link DOWN – reconnecting...");

            if (xSemaphoreTake(xRegMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                holding_reg[REG_STATUS_SYSTEM] &= ~STATUS_ETH_OK;
                holding_reg[REG_CONN_FLAG]      = 0;
                holding_reg[REG_ERROR_CODE]    |= ERR_ETH_FAIL;
                xSemaphoreGive(xRegMutex);
            }

            MBserver.stop();   // tutup koneksi yang ada dengan bersih

            while (!eth_connect()) { vTaskDelay(pdMS_TO_TICKS(5000)); }

            if (xSemaphoreTake(xRegMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                holding_reg[REG_STATUS_SYSTEM] |= STATUS_ETH_OK;
                holding_reg[REG_CONN_FLAG]      = 1;
                holding_reg[REG_ERROR_CODE]    &= ~ERR_ETH_FAIL;
                xSemaphoreGive(xRegMutex);
            }

            if (MBserver.start(MODBUS_PORT, 4, 5000)) {
                Serial.println("[ETH] Modbus server di-restart.");
            }
        }

        vTaskDelayUntil(&xLastWake, pdMS_TO_TICKS(3000));
    }
}

// ─────────────────────────────────────────────────────────────
//  SETUP
// ─────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    while (!Serial) vTaskDelay(pdMS_TO_TICKS(10));

    Serial.println("\n=======================================================");
    Serial.println("  ESP32-S3  |  INFERENSI K-MEANS + MODBUS TCP");
    Serial.println("  Bus         Device   SCK  MOSI MISO  CS");
    Serial.println("  SPI2(FSPI)  W5500     12   11   13   17");
    Serial.println("  SW-SPI      MAX6675   39   --   41   16");
    Serial.println("  I2C         MPU6050   SCL=5 SDA=4");
    Serial.println("  Modbus TCP  IP: 192.168.1.50  Port: 502");
    Serial.println("=======================================================\n");

    // De-assert semua CS sebelum aktivitas SPI clock
    pinMode(PIN_CS_W5500,   OUTPUT); digitalWrite(PIN_CS_W5500,   HIGH);
    pinMode(PIN_CS_MAX6675, OUTPUT); digitalWrite(PIN_CS_MAX6675, HIGH);

    if (ANOMALY_OUT_PIN >= 0) {
        pinMode(ANOMALY_OUT_PIN, OUTPUT);
        digitalWrite(ANOMALY_OUT_PIN, LOW);
    }

    // Buat semua primitif FreeRTOS
    xRegMutex    = xSemaphoreCreateMutex();
    xSpiEthMutex = xSemaphoreCreateMutex();
    xSpiMaxMutex = xSemaphoreCreateMutex();

    configASSERT(xRegMutex    != nullptr);
    configASSERT(xSpiEthMutex != nullptr);
    configASSERT(xSpiMaxMutex != nullptr);

    memset((void*)holding_reg, 0, sizeof(holding_reg));

    // ─────────────────────────────────────────────────────────
    //  Pembuatan task
    //  Core 0 → network tasks (Ethernet, Modbus)
    //  Core 1 → sensor/inferensi task
    // ─────────────────────────────────────────────────────────
    xTaskCreatePinnedToCore(task_ethernet, "eth",    8192, nullptr, 4, &hTaskEthernet, 0);
    xTaskCreatePinnedToCore(task_modbus,   "modbus", 8192, nullptr, 3, &hTaskModbus,   0);
    xTaskCreatePinnedToCore(task_sensor,   "sensor", 8192, nullptr, 3, &hTaskSensor,   1);

    Serial.println("[SETUP] Semua task dibuat.");
}

// ─────────────────────────────────────────────────────────────
//  LOOP – idle; semua pekerjaan dilakukan di dalam FreeRTOS tasks
// ─────────────────────────────────────────────────────────────
void loop() {
    vTaskDelay(portMAX_DELAY);
}