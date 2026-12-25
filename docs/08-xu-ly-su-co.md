# 8. Xử lý sự cố

[← Mục lục](README.md) · Trước: [Vận hành và an toàn](07-van-hanh-an-toan.md) · Tiếp theo: [Hướng dẫn phát triển](09-huong-dan-phat-trien.md)

Sự cố phía Pi (camera, web, Wi-Fi) nằm ở `BalloonYolo/docs/05-van-hanh-su-co.md`. Tên object trong bảng xem bằng UAVObject Browser.

## 8.1 FC không nhận dữ liệu từ companion

Đi theo thứ tự, dừng ở dòng đầu tiên không đạt:

| # | Kiểm tra | Không đạt thì |
|---|---|---|
| 1 | `TaskInfo.Running.VisionTracker` = True | Chưa đặt cổng, hoặc chưa Save và reset |
| 2 | Phía Pi thấy `FC_STATUS` (web hiện `FC: ...` khác `no status`) | Chiều FC → Pi hỏng: đảo TX/RX, sai pad, thiếu GND |
| 3 | `TrackingData.RxFrames` tăng | Xem bảng dưới |
| 4 | `TrackingData.Valid` = True khi có bóng | Tracker chưa thấy bóng, xem web của BalloonYolo |

| `RxFrames` | `RxErrors` | Nguyên nhân thường gặp |
|---|---|---|
| Đứng | Đứng | Dây Pi TX → FC RX hở hoặc đảo; Pi không gửi. Sai baud cũng có thể cho kết quả này |
| Đứng | Tăng | Sai baud (`VisionTrackerSpeed` khác `--vt-baud`), thiếu GND, nhiễu |
| Tăng | Tăng | Mối hàn chập chờn hoặc hai chương trình cùng ghi vào một cổng |

Nếu đã từng thấy FC → Pi chạy mà `RxFrames` đứng thì chỉ một dây hỏng. Quy trình thử từng dây: UART-00 trong [`testcases-followme.md`](../testcases-followme.md).

## 8.2 `FollowMeStatus.State`

| Hiện | Nghĩa |
|---|---|
| `NoData` khi không ở FollowMe | Bình thường: handler chỉ chạy trong mode đó |
| `NoData` khi ở FollowMe | Không có frame nào trong `TrackTimeout`: xem 8.1 |
| `Lost` | Có frame nhưng `valid` = 0 hoặc `Confidence` < `MinConfidence` |
| Chập chờn giữa `Tracking` và `NoData` | Companion gửi quá chậm, cần nhanh hơn khoảng 4 Hz với `TrackTimeout` 300 ms |

## 8.3 Quad không phản ứng dù `Tracking`

| Triệu chứng | Kiểm tra |
|---|---|
| Motor không quay | `Pitch` + `Stick` mà cần ga ở min: đưa ga lên. Hoặc chưa arm |
| Không xoay, `YawRateCmd` khác 0 | So `RateDesired.Yaw` và `ActuatorDesired.Yaw`. `ActuatorDesired.Yaw` phải tăng dần khi quad bị giữ yên; đứng ở mức thấp là firmware cũ, trước bản sửa ga thấp |
| `YawRateCmd` = 0 | Bóng đang ở giữa ảnh, hoặc `State` không phải `Tracking` |
| Quay ngược hướng bóng | **Dừng thử.** Làm INT-01 (ảnh lật gương?), rồi kiểm tra chiều quay motor và mixer với cánh đã tháo |
| Không nghiêng theo bóng | `ElevationControl` có phải `Pitch` không; bóng cao/thấp quá `MaxPitch`? |
| Pitch lắc mỗi lần mất bóng | Bóng mất lâu hơn `TrackTimeout` + `PitchHoldTime` (mặc định 2,3 s) thì thân về ngang rồi nghiêng lại. Tăng `PitchHoldTime`, hoặc giảm khoảng mất bóng. Không thấy trường `PitchHoldTime`: firmware hoặc GCS cũ. Gắn camera song song với thân thì góc phải giữ nhỏ hơn |
| Mất bóng mà quad vẫn nghiêng | Đúng thiết kế trong `PitchHoldTime`. Đặt 0 nếu muốn về ngang ngay |
| Dao động | Kiểm tra `CameraFOV`, `CameraTilt` trước, sau đó [chỉnh gain](03-followme.md#chỉnh-gain) |
| Ga tự trôi trên khung | Đang dùng vòng độ cao: chuyển sang `Pitch` + `Stick` |

## 8.4 Không arm được

Xem alarm trong System Health trước.

| Kiểm tra | Xử lý |
|---|---|
| Switch đang ở FollowMe hoặc chế độ giữ độ cao | Chuyển về Pos1 |
| `ManualControlCommand.Throttle` không âm khi cần ga ở min | Hiệu chuẩn lại Input. Ga chỉ vượt 0 trong một mẫu là lần arm bị huỷ |
| Công tắc arm đã ở ON từ trước | Gạt OFF rồi ON |
| `FlightModeSettings.Arming` = `Always Disarmed` (mặc định) | Chọn cách arm |
| Alarm SystemConfiguration, trạng thái mở rộng FlightMode | Vị trí FollowMe đang bật GPSAssist, khung không phải multirotor, hoặc firmware không có VisionTracker |
| Alarm Attitude trong khoảng 10 s sau khi cấp nguồn | Đang hiệu chuẩn gyro: để yên board |
| Alarm Attitude **không bao giờ hết**, board Omnibus F4 V3 | Nghi do firmware không có baro, xem dưới |

### Omnibus F4 V3: alarm Attitude khi dùng RC nhưng GCS thì arm được

Đọc code cho thấy một nguyên nhân khả dĩ, **chưa kiểm chứng trên board**: firmware Omnibus không có baro nên bộ lọc báo Critical mãi, còn khi bật HITL thì GCS ghi `BaroSensor` giả và alarm hết. Kiểm tra:

1. Không mở HITL. Reset board, để yên 1 phút.
2. Ghi `SystemAlarms.Alarm.Attitude`, `BaroSensor.Altitude`, `RevoSettings.FusionAlgorithm`.
3. Nếu Attitude = Critical, `BaroSensor` toàn 0 và thuật toán không phải `Acro (No Sensors)` thì giả thuyết khớp.

Giải thích và cách xử lý lâu dài: [Omnibus không có baro](05-phan-cung-dau-day.md#53-omnibus-f4-v3-không-có-baro).

## 8.5 GCS và telemetry

| Triệu chứng | Nguyên nhân | Xử lý |
|---|---|---|
| Không kết nối qua HC-05 khi đang cắm USB | USB được ưu tiên, UART ngừng gửi và nhận telemetry | Rút USB |
| Không kết nối qua TX1/RX1 của Omnibus | Đó là cổng **Receiver**, không phải Flexi | Đặt Receiver = `Telemetry`, tốc độ Serial trong GCS = `TelemetrySpeed` |
| Không thấy `FollowMeSettings`, `TrackingData`, hoặc giá trị không cập nhật | GCS và firmware khác bản | Dùng cặp build cùng bộ XML |
| `FollowMeSettings` về mặc định sau khi nạp | Định nghĩa object đã đổi | Đặt lại, xem [6.1](06-cai-dat-cau-hinh.md#61-nạp-firmware) |
| Omnibus không lên sau khi đổi Receiver | Đã chọn `Outputs` hoặc `PPM+Outputs` | [Cứu board](05-phan-cung-dau-day.md#cứu-board-treo-do-chọn-outputs) |
| Omnibus không nhận S.Bus | Receiver đang là `PWM` hoặc `PPM+PWM` | Đổi Receiver |
| PFD trắng trên Linux | Thiếu gói QML | [Lỗi build hay gặp](04-build.md#45-lỗi-build-hay-gặp) |
| WSL2 không thấy board | Kernel WSL2 thiếu HID | Dùng GCS Windows hoặc Linux máy thật |
