s<img width="2048" height="1220" alt="PCB_Screenshot_3D_view_face" src="https://github.com/user-attachments/assets/72d5a45b-624f-46ad-88a7-2267e9fc348a" />
<img width="2048" height="1220" alt="PCB_Screenshot_3D_view_back" src="https://github.com/user-attachments/assets/576a2fb4-2278-4943-be45-aa4baa7b1c5c" />
<img width="1518" height="1220" alt="PCB_Screenshot" src="https://github.com/user-attachments/assets/918b4206-384f-43c5-8b6a-d3381c3c9e45" />
<img width="1403" height="1220" alt="{C570F5A4-AB4E-4E3B-9DC7-AF39109DA53B}" src="https://github.com/user-attachments/assets/0ef1d75a-b912-4304-9a00-a8fdf2022c21" />
<img width="1578" height="1228" alt="{A9520971-5221-4B7A-B6FA-32CC0D9C769F}" src="https://github.com/user-attachments/assets/7a24da1e-69c2-4b51-b3df-674ed05fa59b" />
# Desk Buddy (Project Fallen) (My first ever project. I used a bit of AI but not to do my work, just to help me and guide me. As for example the code, I asked the AI the explain, why i wrote this and not that etc, It helped me a lot to understand but I wrote the code.)

An interactive desktop companion (Because why not, it's fun !) ("Pet Rock") powered by a custom PCB featuring an **ESP32-S3-N16R8**, a **2.0" IPS ST7789 LCD waveshare (320x240)**, and a **DHT22** environmental sensor. I already had the DHT22 sensor.

## Features
- **43-Frame Pixel-Art Mascot (Made by hand !!) (64x64px scaled 2x So it's bigger !):** Dynamically reacts to ambient temperature and humidity with custom frame timings exported from LibreSprite (The software that I used).
- **Room Comfort Bar & Climate Logger:** Real-time comfort score (0–100%)(That I added at the end), plus Min/Max temperature and humidity tracking since boot.
- **3-Button Navigation (`LEFT`, `OK`, `RIGHT`):**
  - **Buddy View:** Pet the rock using `OK` to trigger a happy reaction.(It's like petting him !)
  - **Climate View:** View session Min/Max temperature, humidity, and comfort index.
  - **System View:** Monitor uptime, free PSRAM, and cycle PWM backlight brightness with `OK`.

## Hardware Pinout (ESP32-S3)
| Peripheral | GPIO | Connector |
| :--- | :--- | :--- |
| Button `LEFT` | GPIO 4 | J4 Pin 2 |
| Button `OK` | GPIO 6 | J4 Pin 3 |
| Button `RIGHT` | GPIO 7 | J4 Pin 4 |
| DHT22 Data | GPIO 8 | J5 Pin 2 (10k pull-up on PCB) |
| TFT `DC` / `CS` / `MOSI` / `SCLK` | GPIO 9 / 10 / 11 / 12 | J2 |
| TFT `BLK` (PWM) / `RST` | GPIO 13 / 14 | J2 |

## Build & Flash (Arduino IDE)
1. Select **ESP32S3 Dev Module** with **USB CDC On Boot: Enabled**.
2. Install `Adafruit GFX Library`, `Adafruit ST7735 and ST7789 Library`, and `DHT sensor library`. (Or else it doesn't workk)
3. Open `Code_Fallen.ino` (with `sprites.h` in the same folder) and upload.
