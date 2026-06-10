# 🚀 STM32 FreeRTOS Multisensor Monitor

![STM32](https://img.shields.io/badge/STM32-F1xx-blue?style=for-the-badge&logo=stmicroelectronics)
![FreeRTOS](https://img.shields.io/badge/FreeRTOS-green?style=for-the-badge)
![Keil](https://img.shields.io/badge/Keil-MDK-orange?style=for-the-badge)
![License](https://img.shields.io/badge/License-MIT-yellow?style=for-the-badge)

Hệ thống giám sát đa cảm biến sử dụng **STM32F1xx** và **FreeRTOS**, thu thập dữ liệu từ các cảm biến nhiệt độ/độ ẩm và IMU, truyền dữ liệu qua UART.

---

## 📋 Mục lục

- [Tính năng](#-tính-năng)
- [Phần cứng](#-phần-cứng)
- [Kiến trúc phần mềm](#-kiến-trúc-phần-mềm)
- [Cài đặt & Build](#-cài-đặt--build)
- [Sơ đồ kết nối](#-sơ-đồ-kết-nối)
- [Cấu trúc thư mục](#-cấu-trúc-thư-mục)
- [Tác giả](#-tác-giả)

---

## ✨ Tính năng

- 🌡️ **Đọc nhiệt độ & độ ẩm** — Cảm biến DHT11/DHT22
- 🧭 **Đọc gia tốc & con quay hồi chuyển** — MPU6050 qua I2C
- 📡 **Truyền dữ liệu** — UART / Bluetooth / WiFi
- ⚙️ **Đa nhiệm thời gian thực** — FreeRTOS với nhiều task độc lập
- 📊 **Giám sát liên tục** — Các task chạy song song, không chặn nhau

---

## 🔧 Phần cứng

| Linh kiện | Mô tả |
|---|---|
| STM32F1xx | Vi điều khiển chính |
| DHT11 / DHT22 | Cảm biến nhiệt độ & độ ẩm |
| MPU6050 | Cảm biến gia tốc 3 trục + con quay hồi chuyển 3 trục (I2C) |
| Module UART/BT/WiFi | Truyền dữ liệu không dây hoặc có dây |

---

## 🏗️ Kiến trúc phần mềm

```
FreeRTOS Scheduler
├── Task: Đọc DHT (nhiệt độ/độ ẩm)
├── Task: Đọc MPU6050 (gia tốc/góc quay)
├── Task: Xử lý & đóng gói dữ liệu
└── Task: Truyền UART
```

Các task giao tiếp với nhau qua **Queue** và **Semaphore** của FreeRTOS.

---

## 🛠️ Cài đặt & Build

### Yêu cầu
- [Keil MDK](https://www.keil.com/download/product/) v5.x trở lên
- STM32F1xx Device Pack (cài qua Keil Pack Installer)
- ST-Link driver để nạp firmware

### Build & Nạp
1. Clone repo về máy:
   ```bash
   git clone https://github.com/simonanwork-ui/stm32-freertos-multisensor-monitor.git
   ```
2. Mở file `*.uvprojx` bằng Keil MDK
3. Nhấn **Build** (`F7`)
4. Kết nối ST-Link và nhấn **Download** (`F8`) để nạp firmware

---

## 🔌 Sơ đồ kết nối

| Cảm biến | Chân STM32 |
|---|---|
| DHT Data | PA1 |
| MPU6050 SDA | PB7 (I2C1) |
| MPU6050 SCL | PB6 (I2C1) |
| UART TX | PA9 (USART1) |
| UART RX | PA10 (USART1) |

> ⚠️ Cập nhật lại bảng chân nếu sơ đồ thực tế của bạn khác.

---

## 📁 Cấu trúc thư mục

```
Project/
├── Core/
│   ├── Src/          # Source files chính
│   └── Inc/          # Header files
├── Drivers/
│   ├── STM32F1xx/    # HAL Driver
│   ├── DHT/          # Driver cảm biến DHT
│   └── MPU6050/      # Driver MPU6050
├── Middlewares/
│   └── FreeRTOS/     # FreeRTOS kernel
├── *.uvprojx         # Keil project file
└── README.md
```

---

## 👤 Tác giả

**simonanwork-ui**
- GitHub: [@simonanwork-ui](https://github.com/simonanwork-ui)

---

> 💡 Nếu thấy project hữu ích, hãy ⭐ Star repo để ủng hộ nhé!
