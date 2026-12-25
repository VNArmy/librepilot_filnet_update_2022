# Tài liệu dự án: LibrePilot + FollowMe

Fork của LibrePilot có thêm flight mode **FollowMe**: quad tự giữ một vật ở giữa ảnh camera, nhận vị trí vật từ Raspberry Pi qua UART.

Viết ngày 2026-12-25 theo code của nhánh `feature/visiontracker-followme`, gồm cả các thay đổi FollowMe commit cùng ngày.

> **An toàn.** Tháo cánh khi thử trên bàn. Chưa có cấu hình nào sẵn sàng để bay tự do trên Omnibus F4 V3. Đọc [trang 7](07-van-hanh-an-toan.md) trước khi cấp pin.

## Đọc theo vai trò

| Bạn là | Đọc theo thứ tự |
|---|---|
| **Lập trình viên mới** | [1](01-tong-quan.md) → [2](02-kien-truc-firmware.md) → [3](03-followme.md) → [4](04-build.md) → [9](09-huong-dan-phat-trien.md) |
| **Người vận hành, bay thử** | [1](01-tong-quan.md) → [5](05-phan-cung-dau-day.md) → [6](06-cai-dat-cau-hinh.md) → [7](07-van-hanh-an-toan.md); giữ [8](08-xu-ly-su-co.md) bên cạnh |
| **Người làm companion** | [1](01-tong-quan.md) → [PROTOCOL.md](../flight/modules/VisionTracker/PROTOCOL.md) → `BalloonYolo/docs/03-tich-hop-fc.md` → [3.2–3.6](03-followme.md#32-từ-điểm-ảnh-ra-hướng-thật) |

## Mục lục

| Trang | Nội dung |
|---|---|
| [1. Tổng quan](01-tong-quan.md) | Các thành phần, khả năng, giới hạn, nhánh git |
| [2. Kiến trúc firmware](02-kien-truc-firmware.md) | Module, UAVObject, đường đi của dữ liệu |
| [3. FollowMe](03-followme.md) | Luật điều khiển, mất mục tiêu, bảng setting, chỉnh gain |
| [4. Build](04-build.md) | Firmware, unit test, GCS trên Ubuntu và Windows |
| [5. Phần cứng và đấu dây](05-phan-cung-dau-day.md) | Bảng chân, dây, cấu hình bị cấm, cứu board |
| [6. Cài đặt và cấu hình](06-cai-dat-cau-hinh.md) | Nạp firmware, Hardware, switch, failsafe |
| [7. Vận hành và an toàn](07-van-hanh-an-toan.md) | Arm, thử trên khung, bay tự do |
| [8. Xử lý sự cố](08-xu-ly-su-co.md) | Triệu chứng, kiểm tra, cách sửa |
| [9. Hướng dẫn phát triển](09-huong-dan-phat-trien.md) | Đổi UAVObject, giao thức, thêm board, quy trình test |

Tài liệu liên quan:

- [Giao thức UART](../flight/modules/VisionTracker/PROTOCOL.md) (tiếng Anh)
- [Test case](../testcases-followme.md)
- [Nhật ký tiến độ](../progress.md)
- [Bài báo về chế độ `Pitch`](bai-bao-followme-pitch/README.md): bám hai trục X (yaw) và Y (pitch), phân tích ổn định và đánh giá mô phỏng
- Companion: `BalloonYolo/docs/README.md` trong repo BalloonYolo, thường nằm cạnh repo này

## Trạng thái

| Hạng mục | Mức kiểm chứng |
|---|---|
| Build firmware Omnibus F4 V3 và Revolution | Build được |
| Unit test parser | 12/12 đạt |
| GCS trên Ubuntu 24.04 | Chạy được; Model View và Earth View chưa xác nhận bằng mắt |
| GCS trên Windows 10 | Chạy được; chưa thử nạp firmware |
| Bảng chân Omnibus F4 V3 | Đã thử trên board |
| Telemetry qua TX1/RX1 (Receiver, 115200) | Đã chạy trên board |
| UART hai chiều với Pi | Đã chạy trên board; bảng test chưa điền |
| FC vào FollowMe, báo Tracking với tracker thật | Đã thấy trên board, với firmware cũ hơn |
| Bám mượt, bù độ trễ, bộ lọc, `Pitch` PD | **Chỉ mô phỏng** |
| `ThrustSource` = `Stick` | **Chỉ mô phỏng**, chưa nạp; test FM-29 chưa chạy |
| Giữ pitch khi mất vật (`PitchHoldTime`) | **Chỉ mô phỏng**, chưa nạp; test FM-30 chưa chạy |
| Tuổi ảnh từ Pi (`Age`) | Mới thử mã hoá trên máy tính, chưa chạy với camera thật |
| `CameraFOV` 54/41, `CameraTilt`, `CameraDelay` 180 ms | **Chưa đo** |
| INT-01 (chiều trục ảnh) | Yaw đã xác nhận bằng xoay tay; test chưa hoàn tất |
| Giữ độ cao trên Omnibus F4 V3 | **Không có**: firmware không bật driver baro |
| Giữ khoảng cách tới vật | **Chưa làm** |
| Bay thử (nhóm FLT) | **Chưa chạy** |

## Thuật ngữ

| Từ | Nghĩa |
|---|---|
| **FC** | Flight controller, board điều khiển bay |
| **GCS** | Ground Control Station, phần mềm trên máy tính |
| **Companion** | Máy tính phụ trên quad, ở đây là Raspberry Pi chạy BalloonYolo |
| **UAVObject** | Khối dữ liệu có tên, dùng chung giữa các module và GCS |
| **PFD** | Màn hình bay chính trong GCS |
| **Arm / disarm** | Cho phép / khoá motor |
| **FOV** | Góc nhìn của camera |
| **Khung thử** | Giá giữ quad: xoay được yaw và nghiêng được pitch, không lên xuống |
| **Baro** | Cảm biến áp suất, dùng để đo độ cao |
| **Failsafe** | Hành vi khi mất tín hiệu bộ phát RC |
| **HITL** | Chế độ mô phỏng của GCS, ghi dữ liệu cảm biến giả xuống FC |
| **P1, P2, P3** | Mức ưu tiên của test; P1 là bắt buộc |
