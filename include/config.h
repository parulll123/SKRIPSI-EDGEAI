// └── config.h
// Configuration header for ESP32-S3 Modbus TCP Server
// Include this file in main.cpp to customize parameters

#ifndef CONFIG_H
#define CONFIG_H

// ============================================================================
// DEBUG & LOGGING CONFIG
// ============================================================================
#define DEBUG_MODE              1       // Set 0 to disable debug logs
#define USE_DUMMY_SENSORS       1       // Set 1 to use dummy sensor data
#define LOG_SENSOR_DATA         1       // Log sensor readings every 10 sec
#define LOG_SYSTEM_HEALTH       1       // Log system health every 10 sec

// ============================================================================
// SENSOR CONFIGURATION
// ============================================================================

// MPU6050 I2C Pins
#define MPU6050_SDA             4
#define MPU6050_SCL             5
#define MPU6050_I2C_SPEED       100000  // Hz

// MAX6675 Thermocouple SPI Pins (Separate from W5500)
#define THERMO_CLK              39      // SCK
#define THERMO_CS               40      // CS
#define THERMO_SO               41      // MISO

// Sensor Update Interval (milliseconds)
#define SENSOR_READ_INTERVAL_MS 100     // 10 Hz sampling

// Accelerometer Range (MPU6050)
#define MPU6050_ACCEL_RANGE     MPU6050_RANGE_8_G
#define MPU6050_GYRO_RANGE      MPU6050_RANGE_500_DEG
#define MPU6050_FILTER_BW       MPU6050_BAND_21_HZ

// Temperature Scaling Factor (stored as x10)
#define TEMP_SCALE_FACTOR       10

// Vibration Scaling Factor (accelerometer, stored as x10)
#define VIBRATION_SCALE_FACTOR  10

// ============================================================================
// ETHERNET (W5500) CONFIGURATION
// ============================================================================

// W5500 SPI Pins
#define W5500_CS_PIN            15      // Chip Select
#define W5500_RST_PIN           9       // Reset
#define W5500_INT_PIN           14      // Interrupt (optional)

// Static IP Configuration
#define STATIC_IP_0             192
#define STATIC_IP_1             168
#define STATIC_IP_2             1
#define STATIC_IP_3             50

#define GATEWAY_0               192
#define GATEWAY_1               168
#define GATEWAY_2               1
#define GATEWAY_3               1

#define SUBNET_0                255
#define SUBNET_1                255
#define SUBNET_2                255
#define SUBNET_3                0

#define DNS_0                   192
#define DNS_1                   168
#define DNS_2                   1
#define DNS_3                   1

// MAC Address
#define MAC_ADDRESS             {0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED}

// Ethernet Check Interval (milliseconds)
#define ETHERNET_CHECK_INTERVAL_MS  5000    // 5 seconds

// ============================================================================
// MODBUS TCP CONFIGURATION
// ============================================================================

#define MODBUS_PORT             502     // Standard Modbus TCP port
#define MODBUS_UPDATE_INTERVAL  10      // milliseconds (100 Hz)
#define HOLDING_REG_COUNT       10      // Number of holding registers
#define MODBUS_MAX_CLIENTS      10      // Max concurrent clients

// ============================================================================
// FREERTOS TASK CONFIGURATION
// ============================================================================

// Task 1: Sensor Data Acquisition
#define TASK_SENSOR_STACK_SIZE  4096
#define TASK_SENSOR_PRIORITY    2       // 0=low, 3=high
#define TASK_SENSOR_CORE        0       // Core 0 or 1
#define TASK_SENSOR_NAME        "SENSOR"

// Task 2: Modbus TCP Server
#define TASK_MODBUS_STACK_SIZE  8192    // Larger for networking
#define TASK_MODBUS_PRIORITY    3       // Higher priority for network
#define TASK_MODBUS_CORE        0
#define TASK_MODBUS_NAME        "MODBUS"

// Task 3: Ethernet Monitoring
#define TASK_ETHERNET_STACK_SIZE 4096
#define TASK_ETHERNET_PRIORITY  1       // Lower priority
#define TASK_ETHERNET_CORE      1       // Different core to reduce contention
#define TASK_ETHERNET_NAME      "ETHERNET"

// Mutex Configuration
#define REGISTER_MUTEX_TIMEOUT_MS 100   // Timeout untuk mutex access

// ============================================================================
// SERIAL COMMUNICATION
// ============================================================================

#define SERIAL_BAUD_RATE        115200
#define SERIAL_INIT_DELAY       1000    // ms, wait before printing

// ============================================================================
// ERROR CODES (Bitmask)
// ============================================================================

#define ERROR_NONE              0x00
#define ERROR_TEMP              0x01    // MAX6675 error
#define ERROR_IMU               0x02    // MPU6050 error
#define ERROR_ETHERNET          0x04    // Ethernet error

// ============================================================================
// SYSTEM STATUS CODES
// ============================================================================

#define STATUS_OK               0x00
#define STATUS_WARNING          0x01
#define STATUS_ERROR            0x02

// ============================================================================
// OPTIMIZATION FLAGS
// ============================================================================

// Use tight loop in Modbus task (higher CPU usage, lower latency)
#define MODBUS_TIGHT_LOOP       1

// Enable power-saving techniques
#define ENABLE_POWER_SAVING     0

// ============================================================================
// ADVANCED CONFIGURATION (Caution: Modify with care)
// ============================================================================

// Register auto-update from modbus write
#define MODBUS_ENABLE_WRITE     0       // Allow external Modbus write

// Sensor fusion
#define ENABLE_SENSOR_FUSION    0

// Data buffering for historical data
#define ENABLE_DATA_BUFFER      0
#define DATA_BUFFER_SIZE        100

// ============================================================================
#endif // CONFIG_H
