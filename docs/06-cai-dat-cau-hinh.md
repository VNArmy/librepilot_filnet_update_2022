# 6. Cài đặt và cấu hình

[← Mục lục](README.md) · Trước: [Phần cứng](05-phan-cung-dau-day.md) · Tiếp theo: [Vận hành và an toàn](07-van-hanh-an-toan.md)

Cần có: GCS và firmware từ **cùng một bản build**, board đã đấu dây theo [trang 5](05-phan-cung-dau-day.md), cánh đã tháo.

## 6.1 Nạp firmware

1. Bằng GCS **cũ**: File → Export UAV Settings, lưu file `.uav`.
2. Mở GCS **mới**, nối USB, vào trang Firmware.
3. Bấm **Open**, chọn đúng file: `fw_omnibusf4v3.opfw` hoặc `fw_revolution.opfw`, rồi Flash. Dùng Rescue nếu board không vào được bootloader.
4. File → Import UAV Settings, chọn file đã lưu, lưu vào board.
5. Reset, rồi kiểm tra lại trang Vehicle, Input, Output, Stabilization và Hardware.

> Omnibus F4 V3: không dùng nút tự nâng cấp ở trang Firmware hay Setup Wizard. GCS coi board là Revolution và sẽ nạp nhầm `fw_revolution`.

Khi `FollowMeSettings` đổi định nghĩa giữa hai bản firmware, giá trị đã lưu về mặc định. **Luôn mở lại `FollowMeSettings` sau mỗi lần nạp**, nhất là `ElevationControl` và `CameraFOV`.

## 6.2 Hardware

Configuration → Hardware, rồi Save và reset board.

| | Omnibus F4 V3 (S.Bus, HC-05) | Revolution |
|---|---|---|
| Main | `S.Bus` | Tuỳ receiver |
| Flexi | `VisionTracker` | `VisionTracker` |
| Receiver | `Telemetry` | Tuỳ receiver, ví dụ `PPM` |
| `HwSettings.SBusMode` | `Normal` | `Normal` |
| `HwSettings.VisionTrackerSpeed` | 115200 | 115200 |
| `HwSettings.TelemetrySpeed` | Trùng tốc độ đã cài trong HC-05 | |

- Mỗi lúc chỉ một cổng là `VisionTracker`; chọn cổng mới thì GCS tự bỏ cổng cũ.
- `VisionTrackerSpeed` chỉ sửa được trong UAVObject Browser. Có ba giá trị: 57600, 115200, 230400.
- Trong UAVObject Browser: **Send** gửi xuống FC (mất khi tắt nguồn), **Save** lưu vào flash.
- Omnibus: xem trước [các cấu hình bị cấm](05-phan-cung-dau-day.md#55-cấu-hình-cổng-receiver-bị-cấm-trên-omnibus-f4-v3).

## 6.3 Switch chế độ bay

Configuration → Input → Flight Mode Switch Settings:

| Vị trí | Chế độ | Thrust | Dùng để |
|---|---|---|---|
| Pos1 | Stabilized1 | Manual | Arm, cất cánh |
| Pos2 | Stabilized2 | AltitudeVario (**chỉ board có baro**) | Hover, thoát khỏi FollowMe |
| Pos3 | FollowMe | | Assisted Control = **None** |

Bật GPSAssist cho vị trí FollowMe thì alarm SystemConfiguration thành Critical và không arm được.

## 6.4 `FollowMeSettings` theo tình huống

Ý nghĩa từng trường ở [trang 3](03-followme.md#37-followmesettings).

| Trường | Khung thử (nghiêng pitch được) | Bay tự do (board có baro) |
|---|---|---|
| `ElevationControl` | `Pitch` | **`Climb`** (khác mặc định) |
| `ThrustSource` | `Stick` | Không có tác dụng |
| `CameraFOV` | Theo camera thật | Theo camera thật |
| `CameraTilt` | Theo góc gắn thật | Theo góc gắn thật |
| `PitchHoldTime` | 2000 ms (mặc định). Dài hơn khoảng mất bóng thường gặp | Không có tác dụng ở `Climb` |
| `LostAction` | `Hover` | `Hover` cho các lần bay đầu |
| `AltitudeWindow.Climb` | Không có tác dụng | ≤ chiều cao trần − độ cao vào mode − 1 m |
| Còn lại | Mặc định | Mặc định |

Nhóm test FM dùng một bộ giá trị khác để khớp bảng số mong đợi, xem CFG-BASE trong [`testcases-followme.md`](../testcases-followme.md). Nhớ trả lại sau khi test.

`Climb` chạy trên vòng độ cao của AltitudeVario, nên phải chỉnh `AltitudeHoldSettings` cho quad giữ được độ cao ở Pos2 trước.

## 6.5 Failsafe khi mất RC

`ManualControlSettings.FailsafeFlightModeSwitchPosition`:

| Giá trị | Mất RC khi đang ở FollowMe |
|---|---|
| −1 (mặc định), vòng độ cao điều khiển ga | Vẫn ở FollowMe và **tiếp tục bám** |
| −1 (mặc định), `Pitch` + `Stick` | Ga về `FailsafeChannel.Throttle` (mặc định −1): **motor dừng** |
| 0 (Pos1) | Về Stabilized, ga −1: motor dừng, **đang bay thì rơi** |
| 1 (Pos2) | Về chế độ của Pos2, ga theo `FailsafeChannel.Throttle`. Mặc định −1 làm motor dừng hoặc quad hạ rất nhanh, nên phải đặt giá trị phù hợp |

Trên khung thử, motor dừng là an toàn. Trước khi bay, chọn giá trị và thử bằng test **FM-24**.

## 6.6 Kiểm tra link với companion

1. `TaskInfo.Running.VisionTracker` = True.
2. Trên Pi, dừng BalloonYolo (`sudo systemctl stop balloon-web`), rồi chạy trong thư mục có `vt_sim.py` và `vt_protocol.py`:

   ```bash
   /usr/bin/python3 vt_sim.py /dev/serial0 --static 0 0
   ```

3. Đạt khi: vt_sim in dòng `FC:` mỗi giây, `TrackingData.RxFrames` tăng khoảng 20 mỗi giây, `RxErrors` đứng yên.
4. Gạt Pos3 (không arm): `FollowMeStatus.State` = Tracking.
5. Bật lại BalloonYolo: `sudo systemctl start balloon-web`.

`vt_sim.py` cần pyserial. Không chạy nó cùng lúc với BalloonYolo: hai chương trình sẽ tranh nhau cổng UART.
Không đạt thì xem [xử lý sự cố](08-xu-ly-su-co.md).
