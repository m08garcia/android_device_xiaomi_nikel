# Xiaomi Redmi Note 4 MTK (`nikel`) — LineageOS 20.0 Device Tree

LineageOS 20.0 (Android 13) device tree for the **Xiaomi Redmi Note 4 MediaTek (MT6797M / Helio X20)** — codename **`nikel`**.

> For prebuilt TWRP flashable releases, installation instructions, patches, and build scripts, see the main repository:
> **[`m08garcia/lineageos-20-xiaomi-nikel`](https://github.com/m08garcia/lineageos-20-xiaomi-nikel)**

## Specifications

| Component | Specification |
| --- | --- |
| Device | Xiaomi Redmi Note 4 (MTK / Chinese variant) |
| Codename | `nikel` |
| SoC | MediaTek MT6797M (Helio X20, 10-core ARM64) |
| GPU | ARM Mali-T880 MP4 |
| Display | 1080 × 1920, 480 dpi |
| Kernel | Linux 3.18.22 (`nikel_defconfig`) |
| Vendor Partition | Repurposed stock `cust` (`mmcblk0p26`, 518 MiB) |

## Status
- Display, touch, Mali-T880 GPU, smooth animations: **working**
- Rear (13 MP) & Front (5 MP) cameras (photo, video, flash in Aperture & Open Camera): **working**
- RIL / Dual-SIM / LTE / 3G / 2G / incoming & outgoing calls / SMS: **working**
- Wi-Fi & Bluetooth: **working**
- Audio (speaker, earpiece, mic, 3.5 mm jack, in-call): **working**
- Sensors (auto-rotation/accelerometer, gyro, compass BMI160, auto-brightness & call proximity LTR579): **working**
- IR Blaster (`GPIO135` / `PWM_A`): **working**
- RGB notification/charging LED & capacitive key backlights: **working**
- Widevine L3 DRM (Android 13 AIDL, CDM v17.0.0) & ClearKey: **working**

## Credits
This device tree was adapted for Xiaomi Redmi Note 4 MTK (`nikel`) from the Meizu MX6 (`m95`) LineageOS 20.0 device tree created by **[ReMeizu](https://github.com/ReMeizu)** / **[@nomorecoolnicknames](https://github.com/nomorecoolnicknames)**:
- [`ReMeizu/android_device_meizu_m95`](https://github.com/ReMeizu/android_device_meizu_m95)
- [`ReMeizu/android_device_meizu_common`](https://github.com/ReMeizu/android_device_meizu_common)
