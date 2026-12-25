# 5. Phần cứng và đấu dây

[← Mục lục](README.md) · Trước: [Build](04-build.md) · Tiếp theo: [Cài đặt và cấu hình](06-cai-dat-cau-hinh.md)

> Tháo hết cánh khi đấu dây và thử trên bàn. Mọi UART dùng mức **3,3 V**.

## 5.1 Board hỗ trợ

| | Revolution | Omnibus F4 V3 |
|---|---|---|
| Firmware | `fw_revolution` | `fw_omnibusf4v3` |
| MCU | STM32F405 | STM32F405 |
| Baro | MS5611 | **Firmware không bật driver baro** ([5.3](#53-omnibus-f4-v3-không-có-baro)) |
| La bàn | HMC5883 | Không bật |
| Sóng RFM22B | Có | Không |
| Tên hiện trên GCS | Revolution | **Cũng là Revolution** (chung board ID 0x0903 và bootloader) |

Vì GCS coi Omnibus là Revolution, không dùng chức năng tự nâng cấp firmware: nó sẽ nạp `fw_revolution`. Xem [cách nạp](06-cai-dat-cau-hinh.md#61-nạp-firmware).

## 5.2 Bảng chân

Bảng Omnibus lấy từ cấu hình đã thử trên phần cứng. Không sửa theo sơ đồ mạch trong `hardware/Production/Omnibus F4 Pro/`: đó là board đời khác.

| Cổng trên GCS | Revolution | Omnibus F4 V3 |
|---|---|---|
| Main | USART1: TX PA9, RX PA10 | USART6: TX PC6, RX PC7 |
| Flexi | USART3: TX PB10, RX PB11 | USART3: TX PB10, RX PB11 |
| Receiver (UART) | USART6: TX PC6, RX PC7 | USART1: TX PA9, RX PA10 (pad TX1/RX1) |
| Receiver (PPM) | PB14 | PB8 |

Motor (servo output 1–6):

| Output | Revolution | Omnibus F4 V3 |
|---|---|---|
| 1 | PB0 | PB0 |
| 2 | PB1 | PB1 |
| 3 | PA3 | PA3 |
| 4 | PA2 | PA2 |
| 5 | PA1 | PA1 |
| 6 | PA0 | PA8 |

Omnibus F4 V3 thêm hai điểm:

- S.Bus vào Main qua mạch đảo có sẵn trên board. Để `HwSettings.SBusMode` = `Normal`.
- PB4 là còi. Còi kêu khi bootloader đang chạy là bình thường.

## 5.3 Omnibus F4 V3 không có baro

`pios_config.h` của target này tắt `PIOS_INCLUDE_MS56XX` và không bật driver baro nào khác. Phần dưới suy ra từ code, **chưa đo trên board**:

| Hệ quả | Vì sao |
|---|---|
| Không giữ được độ cao: AltitudeHold, AltitudeVario, FollowMe `Climb` và `Pitch` + `AltitudeHold` **không dùng được** | `PositionState.Down` và `VelocityState.Down` không bao giờ được cập nhật từ cảm biến, nên vòng độ cao không có phản hồi |
| `FollowMeStatus.AltitudeOffset` luôn bằng 0, `AltitudeWindow` không giới hạn được gì | Như trên |
| Alarm Attitude = Critical và **không arm được** với mọi `RevoSettings.FusionAlgorithm`, trừ `Acro (No Sensors)` | `filterbaro.c` trả về Critical cho tới khi nhận đủ mẫu baro |
| Bật HITL trong GCS thì có thể arm được | Khi tuỳ chọn baro của HITL bật, GCS ghi `BaroSensor` giả xuống FC. **Đây không phải độ cao thật, không dùng để bay** |

Cách kiểm tra: mở UAVObject Browser, xem `BaroSensor` có thay đổi khi nâng hạ board không, và ghi lại `RevoSettings.FusionAlgorithm`.

Muốn bay với `Climb` thì dùng Revolution, hoặc bổ sung driver baro cho target Omnibus trước.

## 5.4 Đấu dây khuyến nghị cho Omnibus F4 V3

```mermaid
flowchart LR
    RX[Receiver S.Bus] -->|chân S.Bus| MAIN[Main = S.Bus]
    PI[Raspberry Pi] <-->|UART chéo + GND| FLEXI[Flexi = VisionTracker]
    HC[HC-05] <-->|UART chéo + GND| RCV[Receiver = Telemetry]
```

| Từ | Tới |
|---|---|
| Pi GPIO14 (TXD, chân 8) | PB11 (RX của Flexi) |
| Pi GPIO15 (RXD, chân 10) | PB10 (TX của Flexi) |
| Pi GND | GND của FC |
| HC-05 TXD | PA10 |
| HC-05 RXD | PA9 |
| HC-05 GND | GND của FC |

- TX luôn nối với RX của bên kia. Đảo TX/RX là lỗi hay gặp nhất.
- Không nối 5 V của Pi với FC khi FC đang dùng USB.
- Pi cần nguồn 5 V riêng đủ dòng.
- Kiểm tra mối hàn và từng dây theo test **UART-00** trong [`testcases-followme.md`](../testcases-followme.md).

## 5.5 Cấu hình cổng Receiver bị cấm trên Omnibus F4 V3

| Receiver | Hậu quả |
|---|---|
| `Outputs`, `PPM+Outputs` | **Board treo ngay khi khởi động**, GCS không kết nối được |
| `PWM`, `PPM+PWM` khi Main đang dùng UART | Main mất tín hiệu, vì PWM chiếm PC6/PC7. S.Bus sẽ không hoạt động |

Mặc định Receiver = `PWM`. Với cấu hình mới hoặc sau khi xoá settings, **đổi Receiver trước** rồi mới đặt Main = `S.Bus`.

### Cứu board treo do chọn `Outputs`

Nạp lại firmware không đủ vì settings vẫn nằm trong flash.

1. Giữ nút BOOT, cắm USB để vào chế độ DFU.
2. Trong STM32CubeProgrammer, xoá **sector 2 và 3** (0x08008000–0x0800FFFF, vùng settings). Không xoá sector 0–1, đó là bootloader.
3. Rút USB, cắm lại. Board khởi động với settings mặc định.
4. Import lại settings, **sửa Receiver rồi mới Save và reset**.

## 5.6 Bản đồ flash của Omnibus F4 V3

| Sector | Địa chỉ | Dùng cho |
|---|---|---|
| 0–1 | 0x08000000 | Bootloader (giống Revolution) |
| 2–3 | 0x08008000 | Settings |
| 4 | 0x08010000 | Không dùng |
| 5–9 | 0x08020000 | Firmware |
| 10–11 | 0x080C0000 | Dữ liệu người dùng |
