# 🚀 Hướng dẫn Nạp Firmware & Đọc Log Debug (E73 nRF52840)

Tài liệu tổng hợp các câu lệnh cần thiết để biên dịch, nạp firmware và theo dõi log hệ thống thời gian thực qua mạch nạp ST-Link (SWD), cổng USB CDC-ACM (Type-C) và Bluetooth LE (NUS).

---

## 1. ⚡ Lệnh nạp Firmware (Flash Code)

Mở Terminal / PowerShell tại thư mục dự án và chạy:

```powershell
openocd -f openocd.cfg -c "flash_nrf"
```

> **Tác vụ thực hiện:** Nạp file `build/zephyr/zephyr.hex` vào vi điều khiển nRF52840, tự động xác thực (verify) và reset khởi chạy chip.

---

## 2. 📡 Đọc Log Debug qua ST-Link (Segger RTT)

* **Bước 1 (Terminal 1 - Mở RTT Server):**
  ```powershell
  openocd -f openocd.cfg -c "rtt_log"
  ```
* **Bước 2 (Terminal 2 - Xem log thời gian thực):**
  ```powershell
  .\read_log.ps1
  ```
  *(hoặc dùng `telnet localhost 9090` hoặc PuTTY kết nối Telnet tới `localhost:9090`)*.

---

## 3. 🔌 Kết nối & Đọc Status qua Cáp USB Type-C (USB Virtual COM Port)

Khi bạn cắm cáp USB Type-C từ bo mạch E73 vào máy tính / laptop:

1. **Kiểm tra cổng COM:**
   * Mở **Device Manager** $\rightarrow$ xem mục **Ports (COM & LPT)** để biết số cổng (ví dụ: `COM5`).
2. **Mở kết nối Terminal:**
   * **Dùng PuTTY:** Chọn **Serial**, nhập Serial line: `COM5`, Speed: `115200` $\rightarrow$ bấm **Open**.
   * **Dùng VS Code Serial Monitor:** Chọn `COM5` baud `115200` $\rightarrow$ bấm **Start Monitoring**.
3. **Hoạt động định kỳ:**
   * Cứ mỗi 5 giây, chip sẽ tự động in ra dòng trạng thái:
     `[E73 Heartbeat #X] VBAT: 4120mV | VIN: 5020mV | LED: ON`
4. **Các lệnh gửi qua cổng USB (Nhập trực tiếp từ bàn phím):**
   * `status` $\rightarrow$ Trả về chi tiết: `[USB STATUS] VBAT=... | VIN=... | Chg=... | LED=...`
   * `vbat` hoặc `battery` $\rightarrow$ Trả về: `[USB BATTERY] VBAT=... | ICHG=...`
   * `led on` / `led off` / `led toggle` $\rightarrow$ Điều khiển đèn LED P0.29 qua USB.
   * `ping` $\rightarrow$ Trả về `[USB] pong`.

---

## 4. 📱 Điều khiển qua Bluetooth LE (App nRF Connect for Mobile)

Sau khi kết nối với thiết bị **`E73_BLE_Hub`** và bật **Notify (CCCD)** trên Characteristic TX, gửi các lệnh sau vào Characteristic RX:

| Lệnh gửi (RX) | Phản hồi từ thiết bị (TX) | Mô tả chức năng |
| :--- | :--- | :--- |
| `status` | `STATUS: VBAT=... \| VIN=... \| Chg=... \| LED=...` | Đọc toàn bộ trạng thái hệ thống |
| `vbat` hoặc `battery` | `BATTERY: VBAT=... \| ICHG=...` | Đọc điện áp pin & dòng sạc |
| `ping` | `pong\r\n` | Kiểm tra kết nối BLE |
| `led on` / `1` | `LED: ON\r\n` | Bật đèn LED P0.29 |
| `led off` / `0` | `LED: OFF\r\n` | Tắt đèn LED P0.29 |
| `led toggle` | `LED: ON` (hoặc `OFF`) | Đảo trạng thái đèn LED |

---

## 5. 🛠️ Bảng mã lỗi Zephyr OS thường gặp

| Mã lỗi | Giá trị | Ý nghĩa |
| :---: | :---: | :--- |
| `0` | `0` | Thành công (Success) |
| `-EINVAL` | `-22` | Tham số hoặc cấu hình không hợp lệ |
| `-ENODEV` | `-19` | Thiết bị / ngoại vi chưa sẵn sàng hoặc chưa cắm |
| `-ENOTCONN` | `-107` | Chưa kết nối BLE hoặc chưa cắm cáp USB |
| `-EBUSY` | `-16` | Ngoại vi đang bận (DMA đang truyền) |
| `-EMSGSIZE` | `-90` | Kích thước gói tin vượt quá MTU cho phép |
| `-ETIMEDOUT` | `-116` | Quá thời gian chờ phản hồi (I2C / SPI timeout) |
