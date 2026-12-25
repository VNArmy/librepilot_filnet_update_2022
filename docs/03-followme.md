# 3. Flight mode FollowMe

[← Mục lục](README.md) · Trước: [Kiến trúc firmware](02-kien-truc-firmware.md) · Tiếp theo: [Build](04-build.md)

Code: [`followmehandler.c`](../flight/modules/ManualControl/followmehandler.c). Các số ở trang này là mặc định trong [`followmesettings.xml`](../shared/uavobjectdefinition/followmesettings.xml).

## 3.1 Tóm tắt lệnh

| Trục | `Pitch` + `Stick` (mặc định) | `Pitch` + `AltitudeHold` | `Climb` |
|---|---|---|---|
| Yaw | Tốc độ quay về phía vật | như bên trái | như bên trái |
| Pitch | Nghiêng theo góc ngẩng của vật | như bên trái | 0 (ngang) |
| Roll | 0 (ngang) | 0 | 0 |
| Ga | **Đúng bằng cần ga** | Vòng giữ độ cao | Vòng độ cao, leo/hạ theo vật |
| Cần baro | Không | **Có** | **Có** |
| Dùng khi | Khung thử cho nghiêng pitch | Không nên dùng trên khung | Bay tự do, trên board có baro |

`ThrustSource` chỉ có tác dụng ở `Pitch`. Cần roll, pitch, yaw của bộ phát luôn bị bỏ qua.

> **Không bay tự do với `Pitch`.** Nghiêng pitch làm quad tăng tốc tới hoặc lui. Mô phỏng cho thấy vật thấp hơn thì quad lao tới và vượt qua, vật cao hơn thì quad lùi ra xa. Với `Stick`, mất RC còn làm motor dừng.

## 3.2 Từ điểm ảnh ra hướng thật

1. Nhận `X`, `Y` trong khoảng −1…1 (phải dương, **xuống dương**), so với tâm ảnh.
2. Đổi thành tia nhìn: `[1, X·tan(HFOV/2), Y·tan(VFOV/2)]`.
3. Xoay tia theo `CameraTilt`, rồi theo roll, pitch, yaw của quad **lúc chụp ảnh**.
4. Ra phương vị (cùng hệ với `AttitudeState.Yaw`) và góc ngẩng so với mặt phẳng ngang.

Bước 3 cần thiết vì khi quad nghiêng, mặt ảnh nghiêng theo và hai trục trộn vào nhau, nhất là gần mép ảnh. Méo thấu kính chưa được xử lý ở FC; companion nên gửi toạ độ đã khử méo.

## 3.3 Bù độ trễ

Khi frame tới FC thì ảnh đã cũ. Nếu bỏ qua điều này, chuyển động do chính quad gây ra trông như vật đang chạy, dẫn tới vọt lố.

- FC lưu lịch sử tư thế khoảng 1,2 s (64 mẫu, cách nhau ít nhất 19 ms) và nội suy ra tư thế lúc chụp.
- Tuổi ảnh lấy từ `TrackingData.Age` do companion gửi. Không có (bằng 0) thì dùng `CameraDelay`.
- `CameraDelay` = 180 ms là **ước lượng, chưa đo**.

## 3.4 Lọc và dự đoán

Hướng của vật đi qua bộ lọc alpha-beta với hằng số thời gian `FilterTime`, cho ra vị trí và tốc độ góc. Giữa hai frame, handler (50 Hz) dự đoán vị trí vật từ tốc độ đó, tối đa 0,5 s sau lúc chụp.

Bộ lọc bắt đầu lại khi: vừa mất vật lâu hơn `TrackTimeout`, `TrackId` đổi, hoặc vật nhảy quá 20° so với dự đoán.

## 3.5 Luật điều khiển

**Yaw** (mọi chế độ): `YawRateCmd = Kp · YawError + Kd · tốc độ phương vị của vật`, kẹp ±`MaxYawRate`.

**`Pitch`**: góc đích là góc ngẩng của vật trừ `CameraTilt`, kẹp ±`MaxPitch`. Điểm đặt pitch đi về góc đích với tốc độ:

`PitchKp · (góc đích − điểm đặt) + PitchKd · tốc độ dọc của vật`, kẹp ±`MaxPitchRate`, qua khâu trễ 0,15 s để không giật.

**`Climb`**: `e = góc ngẩng đo được − CameraTilt + ElevationTd · tốc độ dọc`. Trừ `ElevationDeadband`, nhân `ElevationKp`, kẹp ±`MaxClimbRate`. Lệnh leo bằng 0 khi chạm biên `AltitudeWindow` quanh độ cao lúc vào mode. Tốc độ leo được đổi thành "ga ảo" 0,05…1 cho chế độ AltitudeVario; 0,5 là giữ độ cao.

Ví dụ số cho từng vị trí vật (với setting riêng của nhóm test FM) nằm ở mục 1.6 của [`testcases-followme.md`](../testcases-followme.md).

## 3.6 Mất mục tiêu

Một frame "dùng được" là frame có `valid` = 1 và confidence ≥ `MinConfidence`.

```mermaid
stateDiagram-v2
    [*] --> NoData: vào mode, chưa có frame
    NoData --> Tracking: frame dùng được
    Lost --> Tracking: frame dùng được
    Tracking --> Lost: quá TrackTimeout không có frame dùng được,<br/>nhưng frame vẫn tới
    Tracking --> NoData: quá TrackTimeout không có frame nào
    Lost --> NoData: ngừng nhận frame
    NoData --> Lost: frame tới lại nhưng chưa thấy vật
```

- Trong 300 ms đầu sau khi vào mode, trạng thái có thể hiện `Lost` trước khi thành `NoData`.
- **Lost**: link còn sống, companion không thấy vật. **NoData**: không còn frame, nghi ngờ dây, nguồn hoặc phần mềm trên Pi.
- Ở cả hai trạng thái: ngừng quay (yaw rate = 0). Ga: theo cần nếu `Stick`, giữ độ cao nếu dùng vòng độ cao.
- Pitch ở chế độ `Pitch`: **giữ nguyên điểm đặt** thêm `PitchHoldTime` kể từ lúc bị coi là mất vật, rồi mới về ngang. Mặc định là 0,3 + 2 = 2,3 s sau lần cuối thấy vật. Thấy lại vật trong thời gian đó thì bám tiếp từ góc đang giữ, thân không lắc. `PitchHoldTime` = 0 là về ngang ngay.
- `Climb` luôn giữ thân ngang nên không dùng `PitchHoldTime`.
- `LostAction` = `Descend`: sau `LostTimeout` kể từ lần cuối thấy vật (hoặc từ lúc vào mode), hạ với `LostDescentRate` tới khi chạm đất, **không** bị `AltitudeWindow` giới hạn. Sau khi chạm đất quad vẫn armed. Không có tác dụng khi ga lấy từ cần. Quá `LostTimeout` thì hết giữ pitch, nên quad không giữ góc nghiêng khi đang hạ.
- Một vài frame hụt trong `TrackTimeout` không làm gián đoạn chuyển động.

FC không kiểm tra `Seq` và không chọn vật. Bám đúng vật là việc của companion.

## 3.7 `FollowMeSettings`

| Trường | Mặc định | Đơn vị | Ý nghĩa |
|---|---|---|---|
| `CameraFOV.Horizontal` / `.Vertical` | 54 / 41 | ° | Góc nhìn của camera. Đặt lớn hơn thật thì gây vọt lố. Theo README của BalloonYolo cho OV5647, **chưa đo** |
| `CameraTilt` | 0 | ° | Góc gắn camera so với thân, dương khi nhìn lên |
| `CameraDelay` | 180 | ms | Độ trễ dùng khi companion không gửi tuổi ảnh |
| `FilterTime` | 0.25 | s | Lớn hơn thì mượt hơn nhưng bám chậm hơn; 0 là tắt |
| `YawPID.Kp` / `.Kd` | 1.0 / 0.2 | | Gain yaw |
| `MaxYawRate` | 30 | °/s | Giới hạn tốc độ quay |
| `ElevationControl` | `Pitch` | | `Climb` hoặc `Pitch` |
| `ThrustSource` | `Stick` | | `Stick` hoặc `AltitudeHold`; chỉ dùng ở `Pitch` |
| `PitchKp` / `PitchKd` | 1.0 / 0.5 | | Gain của điểm đặt pitch |
| `MaxPitchRate` | 15 | °/s | Tốc độ tối đa của điểm đặt pitch |
| `MaxPitch` | 15 | ° | Góc pitch tối đa |
| `PitchHoldTime` | 2000 | ms | Giữ góc pitch bao lâu sau khi bị coi là mất vật; 0 là về ngang ngay |
| `ElevationKp` | 0.03 | (m/s)/° | Gain leo/hạ ở `Climb` |
| `ElevationTd` | 0.4 | s | Thời gian vi phân ở `Climb` |
| `ElevationDeadband` | 2 | ° | Không leo/hạ trong khoảng này |
| `MaxClimbRate` | 0.3 | m/s | Tốc độ leo/hạ tối đa |
| `AltitudeWindow.Descent` / `.Climb` | 1 / 3 | m | Khoảng độ cao cho phép quanh lúc vào mode |
| `MinConfidence` | 0.4 | | Bỏ frame có độ tin cậy thấp hơn |
| `TrackTimeout` | 300 | ms | Quá thời gian này coi là mất vật |
| `LostTimeout` | 10000 | ms | Chờ trước khi áp dụng `LostAction` |
| `LostAction` | `Hover` | | `Hover` hoặc `Descend` |
| `LostDescentRate` | 0.3 | m/s | Tốc độ hạ của `Descend` |

### Chỉnh gain

Kiểm tra `CameraFOV` (test INT-03) và `CameraTilt` **trước** khi chỉnh gain; FOV sai trông giống gain quá cao.

| Hiện tượng | Thử |
|---|---|
| Lắc yaw qua lại | Kiểm tra FOV, sau đó giảm `YawPID.Kp` từng bước 0,2 |
| Điểm đặt pitch vọt lố | Kiểm tra FOV, sau đó giảm `PitchKp` |
| Bám chậm ở `Pitch` | Tăng `PitchKp` tới 1,5 chỉ khi FOV đã đúng |
| Lệnh rung khi vật đứng yên | Tăng `FilterTime` |
| Báo mất vật chập chờn | Tăng tần số gửi của companion trước, sau đó mới tăng `TrackTimeout` |
| Pitch lắc mỗi lần mất vật | Tăng `PitchHoldTime` cho dài hơn khoảng mất vật thường gặp |
| Mất vật xong pitch nằm lại ở góc cũ quá lâu | Giảm `PitchHoldTime` |

`PitchHoldTime` có hai mặt (số liệu mô phỏng):

- Vật đứng yên ở góc ngẩng 10°, mất 1 / 2 s: thân lắc 4,6 / 8,0° khi không giữ, 0° khi giữ 2 s. Góc gắn camera nghiêng cũng gây lắc như vậy, kể cả khi vật ngang tầm camera.
- Vật chạy lên xuống nhanh quanh đường ngang (±8°, chu kỳ 8 s), mất 2 s: giữ 2 s làm sai số dọc RMS tăng từ 5,1° lên 7,2°, vì vật đã đi chỗ khác.

## 3.8 Object chỉ đọc

**`TrackingData`** (kết quả mới nhất từ companion): `Valid`, `Seq`, `TrackId`, `X`, `Y`, `Width`, `Height`, `Confidence`, `Distance` (m, 0 = không biết, **chưa dùng**), `Age` (ms), `RxFrames`, `RxErrors` (frame hỏng CRC hoặc sai độ dài).

**`FollowMeStatus`**:

| Trường | Ý nghĩa |
|---|---|
| `State` | `NoData`, `Lost`, `Tracking` |
| `YawError` | Góc tới vật, dương là bên phải |
| `ElevationError` | Dương là vật ở trên. `Climb`: so với mặt ngang; `Pitch`: so với trục camera |
| `YawRateCmd` | Lệnh quay, dương là quay phải |
| `ClimbRateCmd` | Lệnh leo, dương là lên; luôn 0 khi ga lấy từ cần |
| `AltitudeOffset` | Độ cao so với lúc vào mode |

Hai object này gửi về GCS tối đa 4 lần mỗi giây, nên `RxFrames` nhảy từng 5 đơn vị ở 20 Hz là bình thường.
