# LibrePilot GCS trên Ubuntu 24.04 / WSL2: nhật ký build và sửa lỗi

Nhánh: `ubuntu24-qt515-osgearth`, tách từ `master` @ `35e84b70` ("update OSG and OSGEarth", 2022-08-18).

## Nhật ký phiên

### 2026-12-25: Giữ góc pitch khi mất bóng ngắn (`PitchHoldTime`)

- Theo yêu cầu người dùng: khi mất bóng ngắn thì giữ góc pitch thay vì về ngang ngay, thời gian giữ cấu hình được.
- Thêm `FollowMeSettings.PitchHoldTime` (ms, mặc định **2000**, 0 = về ngang ngay như trước). Tính từ lúc bị coi là mất vật, nên mặc định pitch đứng yên tới 0,3 + 2 = 2,3 s sau lần cuối thấy bóng. Có tác dụng ở cả `Lost` lẫn `NoData`.
- Quyết định và giả định:
  - Mặc định 2000 ms do Claude chọn: phủ được khoảng trống khoảng 1 s khi companion ở DETECTING, và mất bóng tới 2 s. Người dùng chưa xác nhận con số này.
  - `LostAction` = `Descend` bắt đầu hạ thì hết giữ, để không hạ độ cao khi thân nghiêng.
  - `Climb` không đổi. Yaw khi mất bóng không đổi (dừng quay).
- Code: `followmehandler.c`, `followmesettings.xml`.
- Kiểm tra trên máy tính, **chưa nạp và chưa thử trên board**:
  - So handler cũ và mới trên 300 chuỗi đầu vào ngẫu nhiên mỗi loại: `PitchHoldTime` = 0, `Climb`, và `Pitch` khi không mất bóng đều giống hệt từng bit. Chỉ `Pitch` lúc mất bóng là khác.
  - 4294 lần giữ: điểm đặt trôi thêm không quá `MaxPitchRate` x 0,15 s (đà còn lại lúc mất bóng) rồi đứng yên; không lần nào vừa giữ vừa hạ độ cao.
  - Mô phỏng, camera nghiêng 12,5°, bóng đứng yên, mất 0,5 / 1 / 2 / 3 s: thân lắc 2,6 / 6,0 / 9,9 / 11,7° như trước, giờ là 0 / 0 / 0 / 5,6°.
  - Mặt trái: bóng chạy lên xuống nhanh quanh đường ngang (±8°, chu kỳ 8 s), mất 2 s thì sai số dọc RMS tăng từ 5,1° lên 7,2°. Bay tự do thì quad còn tăng tốc trong lúc giữ nghiêng (15°: khoảng 2,6 m/s²).
  - Build không lỗi: `fw_omnibusf4v3` (opfw 255 000 byte), `fw_revolution` (285 068 byte). Unit test parser 12/12.
  - GCS Windows (`D:/librepilot-win`, chép thêm `followmesettings.xml`): build được, `FollowMeSettings` cùng ID với firmware, mở thử không nối board chạy và thoát với mã 0.
  - Lần build GCS đầu hỏng ở bước link và để lại `UAVObjects.dll` 0 byte; đã build lại với `-j1`. Nguyên nhân nhiều khả năng là ổ C: đầy (còn dưới 1 MB) nên pagefile không tăng được. **Cần dọn ổ C:** trước khi build lần sau.
- `FollowMeSettings` có ID mới `0x3CA5FD9A`: phải dùng firmware và GCS mới cùng nhau, và giá trị đã lưu trên board về mặc định.
- Cập nhật `docs/` (trang 3, 6, 7, 8, mục lục), `testcases-followme.md` (FM-28, thêm FM-30), và bài báo (luật khi mất vật, Hình 8, Bảng 8, số liệu mục 5.6, PDF).
- Việc tiếp theo: nạp firmware, chạy FM-30 khi tháo cánh, rồi thử trên khung xem pitch còn lắc khi mất bóng không. Ghi khoảng mất bóng thật để chỉnh `PitchHoldTime`.

### 2026-12-25: Góc gắn camera 10-15°

- Người dùng cho biết camera gắn nghiêng 10-15° so với thân, chưa nói lên hay xuống. Các kết quả dưới đây là mô phỏng `followmehandler.c` với góc 12,5°, chưa đo trên board.
- **Sửa lại điều đã nói với người dùng:** `CameraTilt` đặt sai không làm bóng lệch khỏi tâm ở `Pitch` (thử 12,5, 0 và −12,5: bóng đều về tâm). Nó chỉ ảnh hưởng nhỏ khi bóng lệch ngang, khớp với nhận xét 3 trong bài báo.
- Góc gắn thật thì có ảnh hưởng, đặt `CameraTilt` đúng cũng không bỏ được:
  - Bóng ngang tầm camera thì quad phải nghiêng đúng bằng góc gắn (camera nhìn lên: chúc mũi). `MaxPitch` 15 chỉ còn dư 0-5° về phía đó; bóng thấp hơn camera 4° (camera nhìn lên 12,5°) là chạm giới hạn, không về tâm.
  - Mất bóng quá `TrackTimeout` thì điểm đặt pitch về ngang rồi quay lại. Bóng đứng yên, mất 0,5 / 1 / 2 s: pitch lắc 2,5 / 5,8 / 9,8°. Camera gắn 0° thì không lắc. Companion đã từng có khoảng trống khoảng 1 s khi DETECTING, nên đây là một nghi vấn nữa cho dao động pitch trên khung, chưa kiểm chứng.
- Cách đo `CameraTilt` trên GCS (disarm, FollowMe, `Pitch`): bóng ngay trước camera, cùng độ cao ống kính, cách khoảng 3 m. `CameraTilt` = −(`FollowMeStatus.ElevationError` + `AttitudeState.Pitch`). Phụ thuộc `CameraFOV.Vertical` đúng.
- Khuyến nghị: gắn camera song song với thân. Nếu không được: `MaxPitch` 25 (trong giới hạn khung cho phép), và sửa firmware để giữ góc pitch khi mất bóng ngắn. (Cập nhật cùng ngày: đã sửa firmware, xem mục `PitchHoldTime`.)

### 2026-12-25: Bài báo về FollowMe `Pitch` (bám cả X và Y)

- Theo yêu cầu người dùng, viết bài theo dạng báo khoa học: `docs/bai-bao-followme-pitch/` (`bai-bao.pdf` 8 trang, nguồn `bai-bao.md`, hình, mã mô phỏng). Tên tác giả và đơn vị để trống chờ điền. Không sửa code firmware.
- **Người dùng chỉnh phạm vi:** "chế độ `Pitch`" (đối lập với `Climb`) nghĩa là bám **cả hai kênh**, X bằng yaw và Y bằng pitch, không phải chỉ kênh Y. Bản đầu chỉ phân tích kênh Y; đã viết lại toàn bộ mô phỏng, mô hình, thí nghiệm, hình và bài cho hai kênh chạy cùng lúc.
- Mô phỏng biên dịch thẳng `followmehandler.c`, lấy mặc định từ file UAVObject đã sinh, động học đủ roll/pitch/yaw. **Tất cả là mô phỏng, chưa đo trên board**; độ trễ, nhiễu và hằng số các vòng tốc độ góc (yaw 0,15 s, pitch 0,08 s) là giả định.
- Kết quả chính:
  - FOV và tuổi ảnh khai báo đúng thì trễ ảnh không ảnh hưởng ổn định. Bóng lệch 15° ngang và 10° dọc, trễ 0,35 s: vọt lố 0 ở cả hai kênh (không bù trễ: yaw 1,45°, pitch 1,20°).
  - Hai kênh gần như độc lập: bóng nhảy ở kênh này làm góc thân ở kênh kia đổi không quá 0,23° trong mọi trường hợp đã thử, kể cả roll tự do, FOV sai hoặc góc gắn sai 10°. Có thể chỉnh từng kênh riêng.
  - Bù trễ **không** giúp bám bóng chuyển động nhanh hơn. Bóng chạy elip ±15° x ±8°, chu kỳ 8 s: sai số RMS tổng 8,1° (X 6,7°, Y 4,7°), do luật điều khiển và vòng trong; phần của bộ ước lượng chỉ khoảng 3° pha trên tổng 37° (X) và 47° (Y).
  - Kênh Y có biên ổn định theo sai số FOV hẹp hơn kênh X. Cả hai ổn định tới hệ số sai FOV 1,8 trong dải đã thử.
  - Kênh X: giữ `YawPID.Kp` x hằng số vòng tốc độ yaw <= 1/4, nếu không thì luật yaw tự vọt lố.
  - Bộ A (`YawPID.Kd` 0,5, `PitchKd` 1, `FilterTime` 0,15, hai Kp giữ 1): sai số tổng giảm 26%, gia tốc lệnh do nhiễu tăng khoảng 2,7 lần, biên ổn định hẹp lại. Là đề xuất để thử, **chưa đổi mặc định**.
  - Tăng `PitchPI.Kp` 2,5 -> 4: sai số bám kênh Y giảm khoảng 12%, cần vòng tư thế thật chịu được.
  - Bay tự do với `Pitch`: giữ được hướng, không giữ được khoảng cách; bóng ra xa cùng độ cao thì quad đứng yên.
- Còn mở: đo FOV ngang/dọc, độ trễ, nhiễu và đáp ứng vòng tốc độ yaw thật; lặp lại bước nhảy từng trục và hai trục, có và không bù trễ, trên khung; đối chiếu số trang của tài liệu [8] (Smith 1957) vì chưa tìm được nguồn xác nhận trực tuyến.
- Đã commit bài báo, mã mô phỏng và code FollowMe mà bài mô tả.

### 2026-12-25: Bộ tài liệu `docs/`

- Theo yêu cầu người dùng, viết bộ tài liệu tiếng Việt: `docs/` ở repo này (mục lục và 9 trang) và `BalloonYolo/docs/` (mục lục và 5 trang). Người đọc: lập trình viên mới, người vận hành/bay thử, người làm companion.
- Phạm vi do người dùng chọn: phần fork tự làm và BalloonYolo, không viết cho toàn bộ LibrePilot upstream.
- `docs/` mô tả trạng thái hiện tại; file này vẫn là nhật ký, không xoá nội dung cũ. Các mục 2, 5, 7, 11 có thêm dòng trỏ sang `docs/`.
- Sửa nhỏ: `README.md` (dẫn tới `docs/`), đầu `testcases-followme.md`, ví dụ Python trong `PROTOCOL.md` (thêm `age_s`). Không sửa code.
- **Phát hiện khi đọc code (chưa đo trên board, chưa sửa):** target `omnibusf4v3` tắt `PIOS_INCLUDE_MS56XX` và không bật driver baro nào khác.
  - Không có phản hồi độ cao: `Climb`, `Pitch` + `AltitudeHold`, AltitudeHold và AltitudeVario không dùng được trên board này. `AltitudeOffset` luôn 0. Hiện không có cấu hình FollowMe nào bay tự do được trên Omnibus.
  - `filterbaro.c` trả Critical cho tới khi có mẫu baro, nên alarm Attitude không hết và không arm được, trừ khi `RevoSettings.FusionAlgorithm` = `Acro (No Sensors)`. HITL ghi `BaroSensor` giả nếu bật tuỳ chọn baro. Đây là giả thuyết mới cho việc "arm bằng RC thì lỗi Attitude, arm từ GCS/HITL thì dễ" (mục 2026-12-23).
  - Ga trôi trên khung với vòng giữ độ cao cũng có thể liên quan, vì vòng này không có số đo độ cao.
- Còn mở:
  - Trên board: ghi `SystemAlarms.Alarm.Attitude`, `BaroSensor.Altitude`, `RevoSettings.FusionAlgorithm` khi không mở HITL (cách làm: `docs/08-xu-ly-su-co.md` mục 8.4).
  - Driver baro cho Omnibus: người dùng quyết định **chưa cần thêm** lúc này (2026-12-25). Repo có `pios_bmp280.c` nếu sau này cần; chưa xác nhận board dùng chip nào.
  - Các lệnh build trong tài liệu được đối chiếu với Makefile và nhật ký, không chạy lại.
- Đã commit `docs/` ở cả hai repo, và code FollowMe mà tài liệu mô tả (hai commit: tuổi ảnh trong giao thức VisionTracker, rồi luật điều khiển). Repo này đã push lên origin; BalloonYolo chưa có remote. Chưa flash.
- Còn lại ở BalloonYolo: phần code gửi tuổi ảnh (`balloon_track.py`, `balloon_web.py`, `vt_link.py`, `vt_protocol.py`) **chưa commit** và chưa chạy với camera thật. FC vẫn chạy được với companion cũ, khi đó dùng `CameraDelay`.

### 2026-12-24: FollowMe `Pitch` lấy ga từ cần ga (`ThrustSource`)

- Quyết định của người dùng: ở chế độ `Pitch`, ga lấy từ cần ga thay cho vòng giữ độ cao. Trên khung quad không lên xuống được nên vòng giữ độ cao đẩy ga tới giới hạn.
- Thêm `FollowMeSettings.ThrustSource`: `Stick` (mặc định) hoặc `AltitudeHold`, chỉ có tác dụng khi `ElevationControl` = `Pitch`. `Climb` luôn dùng vòng giữ độ cao.
- Với `Stick`, ga ra motor bằng đúng cần ga như ở Stabilized. Hệ quả:
  - Cần ga ở min thì motor dừng, quad **không xoay và không nghiêng** theo bóng. Phải đưa ga lên.
  - Để ga min quá `ArmedTimeout` (30 s) thì tự disarm; muốn arm lại phải gạt về Pos1 rồi gạt công tắc arm OFF, ON.
  - Mất RC thì ga về `FailsafeChannel.Throttle` (−1), motor dừng. Trên khung là an toàn, bay tự do thì rơi.
  - `LostAction` = `Descend` không có tác dụng.
  - Arm bằng GCS Control thì ga là cần trên màn hình GCS, không phải cần của bộ phát.
- Code: `followmehandler.c`. Các ngoại lệ "ga thấp" của FollowMe ở `innerloop.c`, `outerloop.c`, `armhandler.c` giờ chỉ áp dụng khi vòng độ cao điều khiển ga; với `Stick` thì như Stabilized.
- Kiểm tra trên máy tính, **chưa thử trên board**:
  - 600 000 bước ngẫu nhiên, chạy song song với bản trước: `Climb` và `Pitch` + `AltitudeHold` trùng từng bit; `Pitch` + `Stick` chỉ khác ga, kiểu ga và `ClimbRateCmd`.
  - Chạy `armhandler.c` với thời gian giả lập: `Stick`, ga min thì disarm sau 30 s; ga 0.4 thì sau 10 phút vẫn armed; công tắc arm OFF thì disarm sau khoảng 1 s. `AltitudeHold`, ga min thì sau 10 phút vẫn armed như trước.
- Build không lỗi, không warning mới: `fw_omnibusf4v3` (opfw 254 968 byte), `fw_revolution` (285 036 byte), `fw_ccf3d`, GCS Windows (`D:/librepilot-win`, chép thêm `followmesettings.xml`). ID của cả 128 object khớp giữa firmware và GCS; `FollowMeSettings` có ID mới `0x59EA9B30`, nên phải dùng firmware và GCS mới cùng nhau và giá trị đã lưu trên board về mặc định. GCS mở thử không nối board: chạy, thoát với mã 0.
- `testcases-followme.md`: thêm FM-29. Sửa cấu hình bay tự do (nhóm FLT) thành `Climb`, trước đó ghi nhầm là dùng mặc định `Pitch`. Sửa UT-01 thành 12 test, INT-04 bước 3 đo ở `Climb`.
- Chưa flash. Đã commit ngày 2026-12-25.
- Còn mở: chạy FM-29 (tháo cánh), rồi thử lại trên khung với ga giữ cố định để xem pitch còn dao động không (nghi vấn ga trôi chưa được kiểm chứng); góc gắn camera (`CameraTilt`) và FOV thật; giữ khoảng cách khi bay tự do.

### 2026-12-23: Tập trung vào `ElevationControl` = `Pitch`

- Người dùng nhắc lại: tập trung vào chế độ `Pitch`. Mục ngay dưới chỉnh nhiều theo `Climb`; các giá trị mặc định ở mục này thay cho mục đó.
- `Pitch` giờ là **mặc định** (trước là `Climb`).
- Luật `Pitch` từ P thành PD: tốc độ điểm đặt = `PitchKp` × (góc đích − điểm đặt) + `PitchKd` × tốc độ dọc của bóng, kẹp bởi `MaxPitchRate`; tốc độ này qua khâu trễ 0.15 s nên điểm đặt không đổi hướng đột ngột.
- Mặc định mới: `PitchKp` 1.0, `PitchKd` 0.5, `FilterTime` 0.35 -> 0.25, `YawPID.Kd` 0.3 -> 0.2.
- Mô phỏng `Pitch` (lý tưởng hoá, không phải số đo trên board), bản đầu tiên -> bản này: độ giật tốc độ điểm đặt 0.28 -> 0.07 °/s mỗi 20 ms; vọt lố khi trễ 0.35 s 0.42° -> 0.10°, thêm FOV sai 1.59° -> 0.22°, thêm nhiễu 4 px và vòng attitude chậm 2.20° -> 0.95°. Bóng dao động ±8°, chu kỳ 8 s: sai số RMS 5.60° -> 4.67°, **vẫn bám chậm**; chu kỳ 5 s không tốt hơn (7.30 -> 7.49).
- Đã thử bù trễ vòng attitude: bám nhanh hơn nhưng điểm đặt giật gấp 5-10 lần, nên bỏ. `PitchKp` 1.5 bám tốt hơn (4.07°) nhưng vọt lố 1.2° nếu FOV sai; chỉ tăng sau khi đã kiểm tra FOV.
- Độ nhấp nhô lệnh yaw với bóng đứng yên, giá trị mặc định cuối: giảm khoảng 14% (không phải 40% như mục dưới).
- `Climb`: 200 000 bước ngẫu nhiên cho đầu ra trùng khít bản trước đó.
- Nghi vấn dao động trên khung (chưa đo): ở `Pitch`, ga vẫn do vòng giữ độ cao (baro) điều khiển. Khung không cho lên xuống nên ga trôi tới 0.9 hoặc 0.2 (đã mô phỏng); ga đổi thì lực điều khiển pitch đổi theo. Cần xem `ActuatorDesired.Thrust` lúc dao động.
- `Pitch` khi bay tự do vẫn chưa giữ được khoảng cách, xem mục "Build lại GCS Windows" bên dưới.
- Build `fw_omnibusf4v3`, `fw_revolution` và GCS Windows qua. `FollowMeSettings` có object ID mới `0x63147424`. Chưa flash.

### 2026-12-23: FollowMe bám mượt hơn, bù ảnh nghiêng và độ trễ

- Yêu cầu của người dùng: bám bóng mượt hơn, khoảng cách làm sau. Người dùng thấy kênh Y dao động, và chỉ ra ảnh bị méo vì mặt phẳng ảnh nghiêng theo pitch cộng góc đặt camera.
- `followmehandler.c`:
  - Tia nhìn qua điểm ảnh được xoay theo `CameraTilt` (mới) rồi roll/pitch/yaw, ra hướng thật của bóng. Đối chiếu với phép chiếu độc lập, 20 000 mẫu ngẫu nhiên: sai số 0.0000°. Chưa xử lý méo thấu kính.
  - Tư thế lấy ở **lúc chụp ảnh** (lưu lịch sử 1.2 s), không phải lúc nhận frame. Tuổi ảnh do Pi gửi (byte 13 của TRACK, trước đây dự trữ; `TrackingData.Age`); không có thì dùng `CameraDelay` (180 ms, ước lượng, chưa đo).
  - Hướng bóng qua bộ lọc alpha-beta (`FilterTime` 0.35 s), dự đoán giữa hai frame. `YawPID.Kd` giờ nhân với tốc độ của bóng (0.05 -> 0.3).
  - Y ở `Climb`: từ P thành PD (`ElevationTd` 0.4 s), `ElevationKp` 0.05 -> 0.03. P dùng góc đo trực tiếp: thử dùng góc đã lọc thì dao động nặng hơn ở cự ly 1 m.
  - Frame hụt lẻ tẻ (valid = 0) không còn làm lệnh về 0 ngay, chỉ sau `TrackTimeout`.
- `CameraFOV` mặc định 80/60 -> 54/41, theo README của BalloonYolo. Giả định: đây là FOV của camera đang dùng, chưa đo. FOV đặt lớn hơn thật làm góc lệch bị tính quá và gây vọt lố.
- Mô phỏng (tự viết, lý tưởng hoá, KHÔNG phải số đo trên board): độ nhấp nhô lệnh yaw với bóng đứng yên giảm khoảng 40%; vọt lố yaw khi trễ 0.35 s và FOV đặt sai 2.8° -> 0.2°. `Climb` cách 1 m, trễ 0.35 s: vọt lố 13.5 -> 4.7 cm. Với FOV vẫn để 80/60, cách 1 m, trễ 0.35 s thì bản mới vẫn dao động khoảng 20 cm (bản cũ 25 cm).
- Với FOV đúng, mô phỏng của bản cũ không dao động duy trì. Vì vậy chưa chắc dao động người dùng thấy là do vòng ngoài; có thể do FOV hoặc PID roll/pitch.
- Kiểm tra: `fw_omnibusf4v3`, `fw_revolution` build qua; 12/12 unit test của parser đạt (liên kết ngoài thư mục build vì file `visiontracker.elf.input_files` bị khoá quyền). GCS Windows build lại (exit 0) với object mới, chưa mở thử. Chưa flash, chưa thử trên board.
- BalloonYolo: gửi tuổi ảnh từ `SensorTimestamp` của Picamera2. Chưa đẩy lên Pi (không kết nối được), chưa chạy với camera thật. Tương thích hai chiều: FC cũ bỏ qua byte này.
- `FollowMeSettings` và `TrackingData` đổi object ID: phải dùng firmware và GCS mới cùng nhau, `FollowMeSettings` trên board về mặc định.
- Còn mở: đo góc gắn camera (`CameraTilt`) và FOV thật; đẩy code lên Pi; FM-27; giữ khoảng cách.

### 2026-12-23: Build lại GCS Windows cho `FollowMeSettings` mới

- Theo yêu cầu người dùng, thêm lựa chọn chỉnh kênh Y bằng góc pitch: `FollowMeSettings.ElevationControl` (`Climb` mặc định, `Pitch`), `PitchKp`, `MaxPitchRate`, `MaxPitch`; luật điều khiển ở `followmehandler.c`. Build `fw_omnibusf4v3` và `fw_revolution` qua, không warning. Mô phỏng trên máy tính: ở `Climb` đầu ra trùng khít bản trước. Chưa flash, chưa thử trên board.
- `FollowMeSettings` đổi object ID (`0xB050F9D4` -> `0xDC11BCE`), nên GCS cũ không đọc được object này với firmware mới, và giá trị `FollowMeSettings` đã lưu trên board không còn dùng (về mặc định).
- Chép `followmesettings.xml` và `followmestatus.xml` sang `D:/librepilot-win` (nhánh `windows-msys2-ucrt64`, chưa commit) rồi build GCS: exit 0. ID của cả 128 object khớp với firmware. Mở thử không nối board: chạy, thoát với mã 0, log chỉ xem thấy các `TypeError` của PFD.
- Người dùng nêu mục tiêu: quad phải bay theo khi vật thể ra xa; leo/hạ tại chỗ không làm được việc đó. Mô phỏng bay tự do (lý tưởng, không nhiễu, bóng 0.3 m, bắt đầu cách 3 m): chế độ `Pitch` hiện tại (nghiêng theo Y) **không đạt** mục tiêu này. Bóng ngang tầm thì Y không đổi theo khoảng cách nên quad đứng yên; bóng thấp hơn 1 m thì quad lao tới và vượt qua; bóng cao hơn 1 m thì quad lùi ra xa. Không dùng `Pitch` khi bay tự do.
- Đề xuất, chờ người dùng quyết định: X -> yaw, Y -> leo/hạ (giữ `Climb`), khoảng cách tính từ `TrackingData.Width` -> pitch tới/lùi (PD, có giới hạn góc). Cùng mô phỏng: giữ được khoảng 2.8-3.7 m khi vật đi xa 0.5 m/s.
- Còn mở: cập nhật `testcases-followme.md` và mục 11 cho chế độ `Pitch`; thử trên bàn (tháo cánh) trước khi lắp cánh; commit ở cả hai nhánh khi người dùng đồng ý.

### 2026-12-23: Quad trên khung không yaw để đưa bóng về tâm

- Người dùng báo: bóng lệch tâm nhưng quad không xoay; quad đặt trong khung, khoá roll. Sau đó hỏi thêm kênh pitch có cùng tình trạng không.
- Không đọc được trạng thái thật: Pi không trả lời ở `192.168.1.222` và `10.42.0.1` (có thể đang phát Wi-Fi riêng, máy này không ở trong mạng đó). Chẩn đoán dựa trên code.
- **Tìm thấy lỗi (đọc code):** `outerloop.c` và `innerloop.c` khởi tạo lại mọi trục ở **mỗi chu kỳ** khi `LowThrottleZeroIntegral` = True (mặc định) và `ManualControlCommand.Throttle` < 0 (stick ga ở min). FollowMe bỏ qua stick ga và FM-22 hướng dẫn để ga min, nên trong FollowMe:
  - Tích phân rate của roll, pitch, yaw luôn bằng 0. Yaw chỉ còn thành phần P: khoảng `YawRatePID.Kp` × `YawRateCmd` (0.0062 × 10 °/s ≈ 0.06), có lẽ không đủ thắng ma sát của khung. Pitch và roll chỉ giữ thăng bằng bằng P.
  - PID độ cao bị `Activate()` mỗi chu kỳ, `pid2_transfer` đặt đầu ra về `StabilizationDesired.Thrust`, tức ga ảo của FollowMe (0.5 khi giữ độ cao). Vòng giữ độ cao thực chất không chạy: ga ra motor gần bằng ga ảo, điểm đặt độ cao bị gán lại bằng độ cao hiện tại mỗi chu kỳ. Khi bay thật với ga min, drone sẽ không giữ được độ cao.
- Sửa: bỏ qua điều kiện ga thấp này khi `FlightStatus.FlightMode` = FollowMe, ở cả `flight/modules/Stabilization/outerloop.c` và `innerloop.c`. Vẫn khởi tạo lại khi disarm. Cùng cách với `armhandler.c` (không tự disarm khi ga thấp ở FollowMe).
- Build `fw_omnibusf4v3` không lỗi, không warning mới (opfw 254 008 byte). Chưa flash, chưa test trên board.
- Thêm FM-26 vào `testcases-followme.md`: kiểm tra trên bàn (tháo cánh) rằng `ActuatorDesired.Yaw` tăng dần khi ga min, và `ActuatorDesired.Thrust` tăng tới `ThrustLimits.Max` khi có lệnh leo mà board không lên được.
- Kênh pitch theo thiết kế: FollowMe giữ pitch = 0 và đưa bóng về tâm theo chiều dọc bằng leo/hạ (AltitudeVario), không bằng nghiêng pitch. Trên khung không cho lên xuống, bóng lệch dọc sẽ không về tâm dù firmware đúng.
- Rủi ro mới do bản sửa, khi thử trên khung có cánh: lệnh leo mà khung giữ độ cao làm ga tăng tới `ThrustLimits.Max` (trước đây đứng ở ga ảo); trục bị khoá mà board không nằm ngang thì tích phân trục đó tăng tới `ILimit`. Khuyến nghị trên khung: `ElevationKp` = 0, bóng ngang tầm camera, disarm trước khi tháo khỏi khung.
- Giả định: người dùng đã arm và đang để stick ga ở min. Chưa xác nhận.
- Người dùng hỏi: vì sao arm bằng RC rất khó, còn arm từ GCS ("HITL") thì dễ. Đọc code (chưa đo, chưa sửa): cả hai cùng đi qua `armhandler.c`, khác nhau ở chất lượng tín hiệu. Bộ GCS Control ghi thẳng `ManualControlCommand` (ga = −1, stick = ±1, không nhiễu; khi bật thì receiver không ghi được object này, RC và failsafe RC bị bỏ qua). Nút Arm của GCS Control chỉ đặt `AccessoryDesired[0]`, nên chỉ arm được khi `Arming` = Accessory 0. Với RC: `Throttle` phải < 0 (dưới `ChannelNeutral`, wizard đặt min + 4%) và stick arm phải vượt 80% hành trình đã hiệu chuẩn suốt `ArmingSequenceTime` (1000 ms). Arm bắt theo **cạnh**: chỉ một mẫu ga vượt neutral là huỷ, và giữ stick tiếp cũng không arm lại, phải nhả stick về giữa rồi gạt lại. `okToArm()` (alarm từ Critical trở lên, mode phải là Manual/Stabilized và ga không phải AltitudeHold/Vario) chỉ được xét ở lúc gạt.
- Người dùng báo: arm bằng RC thì lỗi Attitude. Đọc `filtercf.c` (chưa đo, chưa sửa): alarm Attitude bật (1) sau khi cấp nguồn: 4 s Error rồi 6 s Critical để hiệu chuẩn gyro, `okToArm()` từ chối; (2) trong lúc `Armed` = Arming nếu `AttitudeSettings.ZeroDuringArming` = True (mặc định): Critical trong lúc zero gyro, không huỷ lần arm đang chạy; (3) nếu board rung hoặc lắc lúc đang khởi tạo/zero (tổng phương sai gyro 3 trục > `BoardSteadyMaxVariance` = 5 (°/s)²) thì khởi tạo lại từ đầu, thêm khoảng 10 s alarm. Nghi vấn: khi dùng RC thường vừa cắm pin hoặc chạm vào quad, hoặc quad lắc trong khung (các trục không khoá), còn khi dùng GCS board đã cắm USB nằm yên lâu. Chưa xác nhận mức alarm và thời gian kéo dài.
- Người dùng cho biết đang arm bằng Accessory (công tắc). Ngưỡng công tắc là 20% (`AccessoryVal` ≥ +0.2 để arm, ≤ −0.2 để disarm), nên vấn đề ngưỡng stick 80% không áp dụng. Vẫn còn hai điều: ga < 0 suốt 1 s, và arm chỉ bắt lúc gạt công tắc. Nếu lúc gạt `okToArm()` từ chối (ví dụ Attitude đang Critical hoặc Error) hoặc lần arm bị ngắt, để công tắc ở ON sẽ không bao giờ arm, phải gạt OFF rồi ON lại. Đây là chủ ý an toàn của upstream, không sửa. Ô Arm của GCS Control cũng đặt `AccessoryDesired[0]` nhưng giá trị sạch, và mỗi lần bấm là một lần gạt mới.
- Người dùng phản biện: arm bằng HITL vẫn được, nếu do quad không ổn định thì cả hai phải lỗi. Đúng: plugin HITL không thay `GyroSensor`/`AccelSensor` mà bộ lọc dùng, nên rung lắc không giải thích được sự khác nhau. Giải thích trước đó (hiệu chuẩn sau khi cấp nguồn, rung lắc) bị loại khỏi vai trò nguyên nhân chính.
- Nghi vấn mới (đọc code, chưa đo): khác biệt là tín hiệu ga. GCS Control ghi `Throttle` = −1, còn RC ở min có thể dao động quanh 0 nếu `ChannelNeutral[Throttle]` sát giá trị min thật (trim/subtrim/endpoint đổi sau khi chạy wizard). Trong `armhandler.c`, khi ga không còn < 0 thì `armState` về DISARMED và hàm `return` sớm, **không** gọi `setArmedIfChanged`, nên `FlightStatus.Armed` vẫn là Arming cho tới mẫu ga âm kế tiếp. Trong lúc Arming, `filtercf.c` (`ZeroDuringArming`) đặt `init = UNDONE` mỗi chu kỳ, nên Attitude = Critical. Công tắc vẫn ở ON thì không có cạnh mới, nên không bao giờ arm. Cách này giải thích được cả hai triệu chứng (khó arm, alarm Attitude) mà GCS không gặp. Cần đo `ManualControlCommand.Throttle` khi stick ở min và `FlightStatus.Armed` trong lúc thử.
- Có thể sửa phụ (chưa làm, chờ người dùng đồng ý): khi huỷ arm vì ga không thấp thì đặt ngay `FlightStatus.Armed` = Disarmed, để không kẹt ở Arming và alarm Attitude.
- Còn mở: flash bản mới, chạy FM-26 rồi thử lại trên khung; nếu vẫn không xoay thì đọc `FollowMeStatus.State` / `YawRateCmd`, `RateDesired.Yaw`, `ActuatorDesired.Yaw` / `Thrust`, `ActuatorCommand`; xem `CameraFOV` có đúng camera thật (mặc định 80×60).

### 2026-12-23: Đọc bảng trạng thái web companion (chưa chạy test)

- Bảng: TRACKING no-YOLO, offset 62/21 px, ID 5, frame 3803, VT tx 8.8 Hz, gap 1129 ms, FC Disarmed / Stabilized1, FollowMe NoData.
- `FollowMe = NoData` là bình thường: `followMeHandler()` chỉ chạy khi FlightMode = FollowMe, ngoài mode đó `FollowMeStatus.State` giữ mặc định NoData. Bảng này không cho biết FC có nhận frame hay không.
- Tần số gửi đã lên 8.8 Hz (trước 1.9 Hz), đủ cho `TrackTimeout` 300 ms. Nhưng gap 1129 ms vượt 300 ms: nếu là khoảng trống lớn nhất thì trong FollowMe sẽ chập chờn Lost/NoData; nếu là thời gian từ frame cuối thì lúc chụp companion đang ngừng gửi. Chưa rõ trường này nghĩa là gì (code BalloonYolo nằm trên Pi, không có bản ở máy này).
- Đọc code `E:\MyProjects\librepilot_new\BalloonYolo` (chưa sửa): `gap` là `VtLink.max_gap` (`vt_link.py`), tức khoảng lớn nhất giữa hai frame TRACK kể từ lúc chạy, không bao giờ reset. Nên 1129 ms có thể chỉ là một lần khựng từ trước, chưa chắc lặp lại. Nghi vấn (chưa đo): lần YOLO NCNN chạy đầu tiên (frame 2, `SKIP = 2`), hoặc lúc video tua về đầu khi nguồn là file.
- Khi tracker mất mục tiêu, companion vẫn gửi frame `valid = 0` mỗi frame, nên FC thấy Lost chứ không phải NoData. Đúng theo thiết kế.
- Theo yêu cầu người dùng, sửa BalloonYolo và đẩy lên Pi (`192.168.1.222`, `~/BalloonYolo`):
  - `vt_link.py`: thêm `recent_gap_ms` (gap lớn nhất trong 5 s gần nhất, tính cả thời gian từ frame cuối tới lúc đọc), `late_count` (số lần gap > 300 ms) và `track_timeout_ms`. Vẫn giữ `max_gap_ms`.
  - `balloon_web.py`: dòng VT tx hiện `8.8 Hz, gap5s … ms, >300ms: N (max …)`.
  - Đã test cục bộ với serial giả. Trên Pi: md5 khớp, `py_compile` qua. Bản cũ trên Pi lưu ở `*.bak_20261223_091351`, bản cũ ở máy này lưu trong scratchpad của phiên.
  - Tiến trình đang chạy (PID 1561, terminal pts/0 của người dùng) chưa restart, nên chưa nạp code mới.
- Tiến trình đang chạy với `--imgsz 640`. Nghi vấn chính cho gap ~1.1 s: ở nhánh DETECTING, YOLO 640 chạy mỗi 2 frame (và chạy thêm một lần ngay khi mất mục tiêu) nên mỗi frame chậm. Lần đo 1.9 Hz trước đó cũng khớp với giả thuyết này. Chưa đo.
- Sau khi người dùng restart (đọc `/api/status`): 7.9 Hz, `gap5s` 129 ms, `late_count` 3, `max_gap` 1053 ms, `rx_frames` 328, 0 lỗi CRC, tracker ở TRACKING. FC vẫn Disarmed / Stabilized1 nên FollowMe = NoData (bình thường; người dùng hỏi vì sao vẫn NoData). Muốn thấy Tracking thì phải gạt switch sang vị trí đặt FollowMe (Pos3 theo CFG-BASE); disarmed vẫn được.
- Đọc luồng detect/track trong `balloon_track.py` (chưa sửa). Các điểm thấy được:
  1. Nhánh CamShift dự phòng không bao giờ được dùng: nó đặt `score = 0.45` rồi bị loại bởi `score < 0.46` (dòng 416/418). Thực tế chỉ còn template match ≥ 0.8.
  2. `ColorTracker` có `max_lost`/`fail` nhưng không dùng: chỉ cần 1 frame match hỏng là `_lost()`, reset rồi quay về YOLO, phải đếm lại 5 lần IN. Đây có thể là nguồn chính của các khoảng `valid = 0` và gap.
  3. Nghi vấn đảo màu: `PiCameraSource` xin `RGB888` rồi `COLOR_RGB2BGR`. Theo tài liệu Picamera2, `RGB888` trả mảng thứ tự B,G,R, tức đã là BGR, nên phép đổi này đảo R/B. Chưa kiểm chứng trên Pi.
  4. `inside_count` cộng dồn, không reset khi bóng ra khỏi vòng. Nó cũng tăng cả ở frame không chạy YOLO, vì CentroidTracker giữ object cũ tối đa `max_lost` frame.
  5. INIT có thể xảy ra ở frame không chạy YOLO, khi đó template được cắt theo bbox cũ.
  6. `print()` 3 lần mỗi frame trong `ColorTracker.update()` làm chậm.
- Frame lấy từ stream (`FC: Disarmed FollowMe FM:Tracking`): **chiều Pi -> FC đã thông**, FC vào FollowMe và báo Tracking. Nhưng tracker đang khoá nhầm vào áo người (ID 15, OUT) trong khi bóng nằm chỗ khác, nên FC nhận `valid = 1` cho vật sai.
- Đã xác nhận đảo màu: picamera2 0.3.37 trên Pi ánh xạ `"RGB888": "BGR"` (`request.py:363`).
- Theo yêu cầu người dùng, sửa `balloon_track.py` (+ `--verify-every` trong `balloon_web.py`) rồi đẩy lên Pi (bản cũ: `balloon_track.py.bak_20261223_092829`):
  - Bỏ `COLOR_RGB2BGR` ở `PiCameraSource.read()`.
  - Mất bóng không còn báo LOST ngay: tracker đi tiếp theo dự đoán tối đa `max_lost` (12) frame ở trạng thái `TRACKING coast` và gửi `valid = 0`.
  - CamShift được dùng làm dự phòng với điểm 0.5, nhưng phải còn giống template ≥ 0.5, tối đa 8 frame liên tiếp, và không học template/histogram từ kết quả CamShift.
  - Đếm IN liên tiếp cho cùng một ID và chỉ ở frame có YOLO; INIT chỉ dùng bbox YOLO của chính frame đó. Lưu ý: `--threshold 5` giờ nghĩa là 5 lần YOLO liên tiếp (khoảng 10 frame), nên khoá chậm hơn trước.
  - Mới: đang TRACKING thì cứ 15 frame chạy YOLO kiểm tra lại (`--verify-every`, 0 = tắt). Khớp thì làm mới template; 2 lần liên tiếp không khớp thì `LOST,verify`. Thêm `coasting` và `verify_fail` vào `/api/status`.
  - Bỏ các `print` debug.
  - Test: mô phỏng trên Pi (bóng giả, YOLO giả) đúng ở các tình huống bám theo, bị che 4 và 10 frame (coast, `valid = 0`, bám lại), YOLO không thấy (`LOST,verify`). Nhánh CamShift chưa được kích hoạt trong mô phỏng (template vẫn khớp cả khi làm mờ), nên chưa kiểm chứng. Chưa test với camera thật.
  - Tiến trình đang chạy (PID 4437) vẫn là code cũ, chờ người dùng restart.
- Theo yêu cầu người dùng, tạo git cho `E:\MyProjects\librepilot_new\BalloonYolo` (nhánh `master`, chưa có remote). Lịch sử: `a7fd002` code gốc như trên Pi, `f2824f4` gap5s, `8184c43` sửa tracker, `eb0c17c` thêm `progress.md`. Weight và video lớn không đưa vào git. Nhật ký chi tiết của companion giờ ghi ở `BalloonYolo/progress.md`.
- Người dùng báo: sau LOST chuyển sang DETECTING thì không có Offset X/Y. Đã sửa trong BalloonYolo `28970bd`: DETECTING trả offset và gửi FC (conf YOLO) khi YOLO thấy bóng 2 frame liên tiếp, kể cả khi bóng ở ngoài vòng tròn (`--vt-detect 0` để tắt); lúc coast YOLO chạy mỗi frame để neo lại hoặc báo `LOST,jump`. Trước đó FollowMe giữ heading khi DETECTING nên bóng không vào lại vòng tròn được. Chi tiết trong `BalloonYolo/progress.md`. Đã đẩy lên Pi, chưa restart.
- Người dùng báo "có vẻ lệnh đang bị ngược" (chưa rõ lệnh nào, thấy ở đâu). Đã kiểm tra, **chưa sửa dấu nào**:
  - Code: X > 0 (bên phải ảnh) -> `YawError` > 0 -> `YawRateCmd` > 0 (quay phải); Y < 0 (phía trên) -> leo. Khớp mục 1.6 của `testcases-followme.md` ở cả companion, giao thức và `followmehandler.c`.
  - Đo thật (code mới đã chạy): bóng ở bên phải ảnh, offset +165/-6, FC FollowMe / Tracking. Tính ra `YawRateCmd` khoảng +23 °/s; chưa đọc giá trị thật trên GCS.
  - Camera cùng chiều "lên" với FC: khi FC báo Roll -177° thì ảnh cũng lộn ngược. Bóng đã hiện đúng màu đỏ.
  - Xoay tay (người dùng xác nhận): xoay phải thì `TrackingData.X` giảm, `AttitudeState.Yaw` tăng, và ngược lại. Vậy ảnh không lật gương, yaw đúng dấu, **không cần đổi dấu**. Log từ Pi khớp: 7/7 lần xoay trái có X tăng, yaw giảm; bộ ghi không bắt được lượt xoay phải nào.
  - Chưa kiểm chứng: chiều yaw ở đầu ra motor (`ActuatorDesired.Yaw`, mixer, chiều quay motor).
  - Để ý: trong log, X đổi khoảng 130-165 px mà yaw chỉ đổi 6-7°, trong khi FOV cho khoảng 12-20°. Có thể do trễ hoặc bóng cũng di chuyển; cần kiểm tra bằng INT-03 / xoay 90° đã biết.
  - Tốc độ với `--imgsz 640` khi DETECTING target chỉ 1.0 Hz, gap khoảng 1000 ms, vượt xa `TrackTimeout` 300 ms. Lệnh yaw chỉ có hiệu lực khoảng 0.3 s mỗi giây và dựa trên ảnh cũ khoảng 1 s; FC chỉ bù yaw từ lúc nhận frame, không phải từ lúc chụp. Khi xoay nhanh, lệnh có thể trông như bị ngược.
- Còn mở: xác định "lệnh bị ngược" lúc đầu là số nào; kiểm tra chiều yaw ở motor (tháo cánh); xoay đúng 90° xem yaw có đổi 90° không; chạy `--imgsz 320`; xác nhận màu sau khi bỏ đảo kênh; gạt Pos3 và xem `FollowMeStatus.State`; theo dõi `gap5s` và `>300ms` ở hai trạng thái TRACKING và DETECTING; thử `--imgsz 320`; kiểm tra `TrackingData.RxFrames` / `RxErrors` trên GCS; INT-01 vẫn chưa pass.

### 2026-12-21: Omnibus F4 V3, đổi cổng VisionTracker sang Flexi; kiểm tra INT-01

- Quyết định của người dùng: Receiver (PA9/PA10) = `Telemetry` với HC-05, Flexi (PB10/PB11) = `VisionTracker` nối companion. Main vẫn là `S.Bus`.
- Cập nhật `testcases-followme.md` theo cấu hình này: mục 1.3, CFG-BASE, UART-00, UART-07, UART-08 (nay kiểm tra Receiver làm cổng dự phòng, P2 trên cả hai board), UART-12 (thêm bước chạy cùng telemetry HC-05). Các test này chưa chạy với cấu hình mới.
- Theo yêu cầu người dùng, nhóm FM (mục 6) chạy vt_sim trên Raspberry Pi thay cho máy tính và adapter. Thêm mục 1.7 (đấu dây, bật UART, chép và chạy vt_sim), sửa điều kiện chung của nhóm FM và FM-14. Lần chạy FM trước trên máy tính cần chạy lại trên Pi.
- Kiểm tra trực tiếp trên Pi 4B (chưa chạy test FM nào):
  - Đã chép `vt_sim.py` vào `~/BalloonYolo`. Phải chạy bằng `/usr/bin/python3`, vì venv trên Pi không có pyserial.
  - UART của Pi đã bật (`/dev/serial0` -> `ttyS0`, GPIO14/15 đúng chức năng TXD1/RXD1), không có login shell trên serial.
  - Nghe 5 s ở mỗi tốc độ 115200, 57600, 230400: 0 byte từ FC. vt_sim chạy 8 s không in dòng `FC:`.
  - RX của Pi vẫn ở mức cao khi bật pull-down, nên dây có nối vào một đường đang ở mức cao, nhưng đường đó không có dữ liệu. Cần kiểm tra chân đấu và cấu hình cổng Flexi trước khi chạy FM.
  - Người dùng đảo TX/RX rồi đo lại: FC -> Pi **đạt** ở 115200, FC_STATUS 5.0/s, 0 lỗi CRC, 13 s. Nguyên nhân của `no status` là đấu ngược TX/RX. Chiều Pi -> FC đã gửi 159 frame, chưa xác nhận bằng `RxFrames` trên GCS.
- INT-01: ảnh chụp web companion cho offset 87/23 px, đúng dấu và độ lớn, nhưng là một vị trí và frame đó gửi `valid = 0` (tracker chưa ở nhánh TRACKING). Chưa pass.
- Đọc code companion (`BalloonYolo`, ngoài repo này, chưa sửa): giao thức và phần đọc serial không thấy lỗi rõ ràng.
- Còn mở:
  - Xác nhận chiều Pi -> FC (`RxFrames` tăng, `RxErrors` đứng yên), rồi chạy nhóm FM trên Pi.
  - Companion chỉ gửi 1.9 Hz trong ảnh chụp; `TrackTimeout` 300 ms cần trên khoảng 4 Hz, khuyến nghị 10–30 Hz.
  - Nghi vấn đảo kênh đỏ/xanh ở `PiCameraSource.read()`; cần xác nhận màu thật của bóng.

### 2026-12-21: Omnibus F4 V3, telemetry qua TX1/RX1 không kết nối được GCS

- Phân tích (đọc code): PA9/PA10 (USART1) là cổng **Receiver** trong GCS, không phải Flexi (USART3, PB10/PB11).
- Firmware không có RFM22B nên USB và UART dùng chung một kênh telemetry, USB được ưu tiên: khi USB đang kết nối với máy tính, UART không gửi và không nhận telemetry.
- Sửa `flight/modules/Telemetry/telemetry.c`: tốc độ `TelemetrySpeed` luôn được đặt cho cổng UART. Trước đó, nếu USB đã kết nối lúc module khởi tạo thì UART giữ mặc định 9600.
- Build không lỗi: `fw_omnibusf4v3` (text 250 704 byte), `fw_revolution`.
- Giả định: TX1/RX1 trên board là PA9/PA10, theo mapping đã test trên phần cứng.
- **Kết quả trên board thật (người dùng xác nhận): GCS kết nối được qua TX1/RX1 với Receiver = `Telemetry`, tốc độ 115200** (tốc độ Serial trong GCS phải đặt trùng).
- Còn mở: chưa ghi nhận lần thử này dùng firmware cũ hay bản đã sửa `telemetry.c`, nên bản sửa baud chưa được kiểm chứng riêng.

## Trạng thái hiện tại

GCS build được trên Ubuntu 24.04 với Qt 5.15.13 của hệ thống, GCC 13.3, OSG 3.5.5 và osgEarth 2.8. Đã chạy "tạm ổn" trên Ubuntu (máy thật, VirtualBox) và WSL2.

Nhánh này chỉ chứa thay đổi mã nguồn và tài liệu. Bản nhị phân không được commit vì không nên nằm trong lịch sử git (bản đầu khoảng 103 MB, vượt giới hạn 100 MB/file của GitHub; bản build 2026-10-27 là 82,7 MB). Nếu cần phát hành, đưa file `.tar.gz` lên GitHub Releases.

Build lại ngày 2026-10-27 trên WSL2 Ubuntu 24.04.5 từ commit `25e8c0a5`, theo đúng mục 2 đến 6: không có lỗi biên dịch, bản giải nén qua bước kiểm tra ở mục 6 (chạy offscreen). Đóng gói giờ dùng `make gcs_bundle_osg` (mục 6).

Còn mở:

- Model View / Earth View: bản sửa cuối (dùng chung GL context với Qt Quick, mục 4.3) là bản đang chạy "tạm ổn". Trước bản sửa đó hai view này hiện màu đen hoặc trống. Cần xác nhận lại trên máy thật rằng mô hình 3D và địa cầu render đúng, không chỉ là không crash.
- USB trên WSL2 chưa dùng được (mục 7).
- Danh sách hạn chế khác ở mục 9.

Nhánh `feature/visiontracker-followme` thêm flight mode FollowMe nhận dữ liệu tracking qua UART (mục 11). Đã build và unit test, chưa thử trên phần cứng.

## 1. Nguồn mã

| Nguồn | Kết quả |
|---|---|
| `bitbucket.org/librepilot/librepilot`, nhánh `next` | Không truy cập được từ sandbox build (bị chặn bởi allowlist mạng). |
| Mirror `github.com/librepilot/LibrePilot`, nhánh `next` | Cũ: HEAD `8c101adc`, tháng 2/2019. Build được nhưng thiếu 120 commit. |
| Fork `github.com/VNArmy/librepilot_filnet_update_2022`, nhánh `master` | Dùng bản này. HEAD `35e84b70` chứa `8c101adc` và `70d5fd3` trong lịch sử. |

So với mirror 2019, fork này đã có sẵn các fix cho GCC 13 / Qt 5.15 (thiếu `#include <qpainterpath.h>` trong qwt, lỗi lấy địa chỉ rvalue trong `flightlogmanager.cpp`). Những fix đó không cần làm lại.

Các host `download.qt.io` và `download.librepilot.org` cũng bị chặn, nên không dùng được script tải Qt SDK và OSG/osgEarth của Makefile (`make qt_sdk_install`, `make osg_install`, `make osgearth_install`).

## 2. Môi trường build

> Hướng dẫn hiện hành: [docs/04-build.md](docs/04-build.md).

- Ubuntu 24.04 x86_64, GCC 13.3.0, Qt 5.15.13 từ apt (không dùng Qt SDK 5.9 của dự án; Makefile tự rơi về `qmake` hệ thống khi không có `tools/qt-*`).
- Python 2 không còn trên 24.04 nhưng build gọi cứng `python2`, nên cần shim:

```bash
sudo ln -sf /usr/bin/python3 /usr/local/bin/python2
```

- Gói apt cho build:

```bash
sudo apt-get install -y build-essential git curl gdb wget debhelper p7zip-full \
  unzip flex bison libsdl1.2-dev libudev-dev libusb-1.0-0-dev mesa-common-dev \
  libgl1-mesa-dev libglu1-mesa-dev qtbase5-dev qtbase5-dev-tools qtdeclarative5-dev \
  qtquickcontrols2-5-dev qtmultimedia5-dev qtscript5-dev qttools5-dev \
  qttools5-dev-tools libqt5svg5-dev libqt5serialport5-dev libqt5sql5-sqlite \
  libqt5opengl5-dev qml-module-qtquick2 qml-module-qtquick-controls \
  qml-module-qtquick-controls2 qml-module-qtquick-window2 \
  qml-module-qtquick-layouts qml-module-qtqml-models2 patchelf cmake \
  libgdal-dev libgeos-dev libcurl4-openssl-dev libsqlite3-dev libpng-dev zlib1g-dev
```

- WSL2: build trong filesystem ext4 của distro (ví dụ `~/librepilot`), không build trên `/mnt/<ổ>`. File `ext4.vhdx` của distro mặc định nằm trên C:. Lần build 2026-10-27 (gói apt, OSG, osgEarth, GCS, đóng gói) làm distro dùng 5,4 GB và vhdx lớn tới 6,2 GB. Ổ chứa vhdx hết chỗ thì ext4 bên trong hỏng (mục 8 dòng 19).
- Máy có ít bộ nhớ ảo trống (RAM 16 GB, VM WSL nhận khoảng 7,8 GB, C: gần đầy) phải giảm `-j`: `-j6` làm VM WSL bị tắt ngang (mục 8 dòng 20), còn `-j3` build xong cả osgEarth lẫn GCS.

## 3. Thay đổi mã nguồn trong nhánh này

| File | Vấn đề | Sửa |
|---|---|---|
| `make/scripts/version-info.py` | Script Python 2: `print x`, output `subprocess` là `bytes`, duyệt `bytes` ra số nguyên. | Port sang Python 3: `print()`, `universal_newlines=True` trong `_exec`, `hex(c)` thay `hex(ord(c))`, decode/encode UTF-8 khi điền template. |
| `ground/gcs/src/plugins/coreplugin/authorsdialog.py` | Mở template ở chế độ nhị phân rồi gọi `str.replace`. | Mở file ở chế độ text (`"r"`, `"w"`). |
| `ground/gcs/src/libs/osgearth/osgQtQuick/OSGCamera.cpp` | osgEarth 2.8 chuyển `LogarithmicDepthBuffer` sang module Util. | `#include <osgEarthUtil/LogarithmicDepthBuffer>` |
| `ground/gcs/src/libs/osgearth/osgQtQuick/OSGSkyNode.cpp` | `SkyNode` nằm trong `osgEarth::Util`, `create()` cần `MapNode`. | Đổi include, namespace và gọi `osgEarth::Util::SkyNode::create(mapNode)`. |
| `ground/gcs/src/libs/osgearth/osgQtQuick/ga/OSGEarthManipulator.cpp` | `EarthManipulator` nằm trong osgEarthUtil. | `#include <osgEarthUtil/EarthManipulator>` |
| `ground/gcs/src/libs/osgearth/osgearth_dependencies.pri` | Thiếu link `osgEarthUtil`, lỗi `undefined symbol LogarithmicDepthBuffer::uninstall` khi load plugin. | Thêm `-losgEarthUtil` (Linux/macOS và nhánh win32). |
| `ground/gcs/src/plugins/pfdqml/pfdqmlgadgetwidget.cpp` | `saveState()`/`restoreState()` dùng `m_pfdQmlContext` khi QML chưa load được, gây segfault trong `PfdQmlContext::modelFile()` lúc bấm "Save GCS default settings". | Kiểm tra null trước khi gọi. |
| `ground/gcs/src/libs/osgearth/utils/qtwindowingsystem.cpp` | Xem mục 4.3. | Dùng chung context Qt Quick khi có; `makeCurrentImplementation` làm context current lại bằng surface của chính nó. |
| `ground/gcs/src/libs/osgearth/osgQtQuick/OSGViewport.cpp` | Xem mục 4.3. | Lưu và khôi phục context Qt Quick quanh các traversal của OSG; `createFramebufferObject` tự làm context current nếu cần. |
| `ground/gcs/src/app/main.cpp` | OSG không tìm thấy plugin (`osgPlugins-3.5.5/`, plugin osgEarth) khi bản cài nằm ở thư mục bất kỳ: "file not handled" với `.3ds`, `.png`, `.earth`. | Đặt `OSG_LIBRARY_PATH=<bin>/../lib/librepilot-gcs` lúc khởi động (giữ giá trị cũ nếu người dùng đã đặt). |

Các log chẩn đoán `[DIAG]`/`[DIAG2]` dùng trong lúc debug đã được bỏ khỏi nhánh này.

## 4. OpenSceneGraph và osgEarth

### 4.1 OSG 3.5.5

Lấy bản build sẵn của LibrePilot từ repo `librepilot/librepilot.github.io` (file `tools/osg-3.5.5-linux-x64.tar.gz`, khoảng 13 MB). Bản này chạy được trên Ubuntu 24.04 không cần build lại.

```bash
git clone --depth 1 --filter=blob:none --sparse https://github.com/librepilot/librepilot.github.io lpio
cd lpio && git sparse-checkout set --no-cone /tools/osg-3.5.5-linux-x64.tar.gz
tar -xzf tools/osg-3.5.5-linux-x64.tar.gz -C <repo>/tools/
# tạo <repo>/tools/osg-3.5.5-linux-x64/{bin,include,lib64}
```

Tên thư mục phải đúng `tools/osg-3.5.5-linux-x64` vì `make/tools.mk` tìm `OSG_SDK_DIR` ở đó.

### 4.2 osgEarth 2.8

Bản build sẵn `osgearth-2.8-linux-x64` không dùng được: link với `libgdal.so.1` và cần symbol `CURL_OPENSSL_3` của libcurl cũ. Build lại từ source với GDAL 3.8.4 và GEOS 3.12.1 của Ubuntu 24.04, áp hai patch có sẵn trong repo:

```bash
git clone --branch osgearth-2.8 --depth 1 https://github.com/gwaldron/osgearth osgearth-src
cd osgearth-src
patch -p1 < <repo>/make/3rdparty/osgearth/osgearth-remove-deprecated-call.patch
patch -p1 < <repo>/make/3rdparty/osgearth/osgearth-geos-3_6_1-support.patch
mkdir build && cd build
export LD_LIBRARY_PATH=<repo>/tools/osg-3.5.5-linux-x64/lib64
cmake .. -DCMAKE_BUILD_TYPE=Release -DOSGEARTH_USE_QT=OFF \
  -DOSG_DIR=<repo>/tools/osg-3.5.5-linux-x64 -DOSGEARTH_INSTALL_SHADERS=ON \
  -DDYNAMIC_OSGEARTH=ON -DDYNAMIC_OPENSCENEGRAPH=ON \
  -DCMAKE_INSTALL_PREFIX=<repo>/tools/osgearth-2.8-linux-x64
make -j$(nproc) && make install
```

Thư mục cài phải tên `tools/osgearth-2.8-linux-x64` (Makefile tìm `OSGEARTH_SDK_DIR` ở đó). Không cần vá thêm mã osgEarth.

### 4.3 Tích hợp OSG với Qt Quick (phần mất nhiều thời gian nhất)

`OSGViewport` là một `QQuickFramebufferObject`. Qt Quick bind sẵn FBO rồi gọi `render()`; thiết kế gốc để OSG vẽ thẳng vào FBO đó nên OSG phải dùng chung GL context với Qt Quick. Cửa sổ OSG là `GraphicsWindowQt` (windowing system "MyQt", file `qtwindowingsystem.cpp`).

Ba lỗi chồng lên nhau:

1. Mã gốc: khi mượn context của Qt (`_owned == false`), `makeCurrentImplementation()` không bao giờ gọi `makeCurrent()`. Sau khi OSG nhả context, lần sau nó không lấy lại được, log `context is not current`, viewport đen.
2. OSG nhả context sau traversal. Khi `synchronize()` / `render()` trả về, Qt Quick không còn context current:
   - `createFramebufferObject()` crash vì `shareGroup` null khi chuyển từ PFD sang Model View / Earth View.
   - `QSGRenderer::renderScene()` crash trong `QOpenGLContext::functions()`.
3. `winContext->makeCurrent(window)` trả về `false` với cửa sổ offscreen của `QQuickWidget`. Phải dùng `winContext->makeCurrent(winContext->surface())`.

Cách sửa trong nhánh:

- `realizeImplementation()`: có context current thì dùng chung (`_owned = false`, gán rõ để GC đã từng owned rồi realize lại không xoá nhầm context của Qt); không có thì tạo context + `QOffscreenSurface` riêng.
- `makeCurrentImplementation()`: nếu context chưa current thì `makeCurrent()` bằng `_surface` (owned) hoặc `_glContext->surface()` (dùng chung).
- `synchronize()` và `render()`: lưu context + surface của Qt Quick trước `advance/eventTraversal/updateTraversal` và `renderingTraversals`, khôi phục sau đó nếu bị đổi.
- `createFramebufferObject()`: nếu không có context current thì làm current context của `QQuickWindow` bằng surface của chính nó trước khi tạo FBO.

Một hướng thử bị bỏ: luôn tạo context riêng cho OSG. Hướng này hết "context is not current" nhưng OSG vẽ vào context khác, không phải FBO mà Qt Quick hiển thị, nên view trống.

## 5. Build GCS

> Hướng dẫn hiện hành: [docs/04-build.md](docs/04-build.md).

```bash
git clone -b ubuntu24-qt515-osgearth https://github.com/VNArmy/librepilot_filnet_update_2022.git
cd librepilot_filnet_update_2022
# chuẩn bị tools/osg-3.5.5-linux-x64 và tools/osgearth-2.8-linux-x64 như mục 4
export LD_LIBRARY_PATH=$PWD/tools/osg-3.5.5-linux-x64/lib64:$PWD/tools/osgearth-2.8-linux-x64/lib64
make gcs_qmake
make gcs -j$(nproc)
# kết quả: build/librepilot-gcs_release/{bin,lib,share}
```

OSG/osgEarth được bật mặc định trên Linux. Muốn build không có 3D: `make GCS_WITH_OSG=0 GCS_WITH_OSGEARTH=0 gcs`.

Nếu đổi `osgearth_dependencies.pri`, xoá `libGCSOsgEarth.so*` cũ trong build tree để buộc link lại.

## 6. Đóng gói bản chạy độc lập

Makefile không tự copy OSG/osgEarth vào bản build, nên có target riêng (chỉ trên Linux):

```bash
make gcs_bundle_osg
# kết quả: build/librepilot-gcs_release/librepilot-gcs-with-osgearth-linux-x86_64.tar.gz
```

Target này chạy `make gcs` trước, rồi gọi `make/scripts/gcs-bundle-osg-linux.sh` với `OSG_SDK_DIR` / `OSGEARTH_SDK_DIR` của `make/tools.mk`. Script làm các bước trước đây phải chạy tay:

1. Copy thư viện lõi OSG và osgEarth (`lib64/*.so*`) vào `lib/librepilot-gcs`, cùng thư mục với `libGCSOsgEarth`, rồi `patchelf --set-rpath '$ORIGIN'`.
2. Copy plugin osgEarth (`osgdb_earth.so`, `osgdb_osgearth_*.so`, `osgdb_kml.so`, ...; 55 file) vào cùng thư mục đó, rpath `$ORIGIN`. osgEarth build từ source theo mục 4.2 cài các plugin này vào `lib64/osgPlugins-3.5.5/` chứ không phải `lib64/`, nên bản hướng dẫn tay trước đây (chỉ copy `lib64/*.so*`) bỏ sót chúng.
3. Copy 89 plugin đọc file của OSG (.3ds, .png, .osg, ...) vào `lib/librepilot-gcs/osgPlugins-3.5.5/`, rpath `$ORIGIN/..`.
4. Build lại `osgdb_png.so` từ source OSG 3.6.5, vì bản build sẵn cần libpng12 mà 24.04 không còn. Source được sparse clone vào `downloads/osg-3.6.5-png-src`, chỉ clone ở lần chạy đầu. Lệnh link có thêm `-Wl,-rpath-link` tới `lib64` của OSG để `ld` tìm được các phụ thuộc gián tiếp của `libosgDB` mà không cần `LD_LIBRARY_PATH`.
5. Copy shader/resource của osgEarth vào `share/librepilot-gcs/osgearth-resources`.
6. Nén `bin lib share` (thiếu `lib` thì bản chạy hỏng, xem mục 8 dòng 3).

Chạy lại target nhiều lần được. Vì target build `gcs` trước, nếu cây mã có thay đổi chưa commit thì `libVersionInfo` được build lại với nhãn `-dirty`; nên commit trước khi đóng gói bản phát hành. Ngày 2026-10-27, file nén do target tạo ra trùng từng byte với bản đóng gói tay đã kiểm tra (806 mục), chỉ khác `libVersionInfo` vì nhãn `-dirty`.

Kiểm tra trước khi phát hành: giải nén ra thư mục mới, `unset LD_LIBRARY_PATH OSG_LIBRARY_PATH`, dlopen từng plugin GCS và OSG (ví dụ `python3 -c "import ctypes; ctypes.CDLL('lib/librepilot-gcs/plugins/LibrePilot/libPfdQml.so')"`), rồi chạy `QT_QPA_PLATFORM=offscreen ./bin/librepilot-gcs` và grep log tìm `file not handled` / `context is not current`. Chỉ chạy `-version` thì chưa đủ để kết luận.

- Kết quả ngày 2026-10-27: dlopen 206 file OK, 5 lỗi, đúng là 5 plugin OSG lệch ABI ở mục 9 (`osgdb_curl`, `osgdb_gdal`, `osgdb_jp2`, `osgdb_ogr`, `osgdb_tiff`). GCS khởi động trong khoảng 2 giây, PFD load được, log không có `file not handled`, `context is not current` hay `cannot open shared object`. Bước này không mở Model View / Earth View, nên chưa nói được gì về việc chúng render đúng.
- GCS không thoát khi nhận SIGTERM. Dùng `timeout -k 5 40 ./librepilot-gcs` để tiến trình chắc chắn bị kill; `timeout 40` không có `-k` sẽ treo.

## 7. Cài đặt và chạy trên máy người dùng (Ubuntu 24.04 / WSL2)

> Xem thêm: [docs/04-build.md](docs/04-build.md), [docs/08-xu-ly-su-co.md](docs/08-xu-ly-su-co.md).

```bash
sudo apt install -y libqt5core5t64 libqt5widgets5t64 libqt5qml5 libqt5quick5 \
  libqt5quickwidgets5 libqt5svg5 libqt5xml5t64 libqt5network5t64 libqt5multimedia5 \
  libqt5serialport5 libqt5sql5t64 libqt5printsupport5t64 libusb-1.0-0 libudev1 \
  libsdl1.2debian libgl1 libpulse0 \
  qml-module-qtquick2 qml-module-qtquick-controls qml-module-qtquick-controls2 \
  qml-module-qtquick-window2 qml-module-qtquick-layouts qml-module-qtqml-models2 \
  libgdal34t64
tar -xzf librepilot-gcs-with-osgearth-linux-x86_64.tar.gz
cd <thư mục giải nén>/bin && ./librepilot-gcs
```

- `qml-module-qtquick-controls` (QtQuick.Controls 1) là bắt buộc cho PFD: `TooltipArea.qml` dùng nó, thiếu sẽ báo `Type PfdView unavailable` và PFD trắng.
- `libgdal34t64`: osgEarth build trên 24.04 link với `libgdal.so.34`. Cài qua apt thay vì đóng gói kèm khoảng 102 thư viện phụ thuộc của GDAL.
- Thiếu mục PFD trong Options hoặc gadget hiện trống sau nhiều lần thử: file cấu hình người dùng có thể đã hỏng. Đổi tên để GCS tạo lại từ mặc định:

```bash
mv ~/.config/LibrePilot/"LibrePilot GCS.xml" ~/.config/LibrePilot/"LibrePilot GCS.xml.bak"
mv ~/.config/LibrePilot/"LibrePilot GCS.db" ~/.config/LibrePilot/"LibrePilot GCS.db.bak" 2>/dev/null
```

- Chạy đúng bản vừa giải nén. Có lần lỗi `libosgSim.so.145` vẫn xuất hiện sau khi đã sửa vì đang chạy bản cũ nằm trong `~/.local/share/Trash`.

### USB

Board dùng USB HID (plugin `opHID`, cần `/dev/hidraw*`). Cài udev rule có sẵn trong repo:

```bash
sudo cp package/linux/45-uav.rules /etc/udev/rules.d/
sudo udevadm control --reload-rules && sudo udevadm trigger
# rút và cắm lại board
```

| Môi trường | Kết quả | Lý do |
|---|---|---|
| Ubuntu máy thật | Chạy | Kernel desktop có đủ driver HID. |
| VirtualBox Ubuntu | Chạy | VirtualBox giả lập USB host controller, kernel khách dùng driver HID bình thường. |
| WSL2 + usbipd | `lsusb` thấy board nhưng GCS không kết nối | Kernel WSL2 mặc định nhiều khả năng thiếu `CONFIG_HIDRAW`/`CONFIG_USB_HID`, nên không tạo `/dev/hidraw*`. Kiểm tra: sau `usbipd attach`, xem `dmesg | tail` và `ls /dev/hidraw*`. |
| Docker Desktop trên Windows | Như WSL2 | Container dùng chung kernel WSL2/Hyper-V. Docker bên trong VM VirtualBox thì dùng được với `--device=/dev/hidrawN`. |

Muốn dùng USB trên WSL2 phải build kernel WSL2 tuỳ chỉnh bật HIDRAW và USB HID, trỏ `.wslconfig` sang kernel đó. Cách ít tốn công hơn là dùng VirtualBox hoặc Ubuntu máy thật cho việc nối board.

## 8. Lịch sử debug (triệu chứng, nguyên nhân, cách sửa)

| # | Triệu chứng | Nguyên nhân | Sửa |
|---|---|---|---|
| 1 | Build dừng ở bước sinh version info | Script Python 2 | Port Python 3 + shim `python2` |
| 2 | File `.o` rỗng, link lỗi | Lệnh build bị ngắt giữa chừng do timeout của sandbox | `find build -name '*.o' -size 0 -delete`, build lại |
| 3 | `libUtils.so.1: cannot open shared object` | File nén chỉ có `bin/` | Nén đủ `bin lib share`, kiểm tra bằng cách giải nén ra thư mục mới |
| 4 | Không có 3D PFD | Build với `GCS_WITH_OSG=0` vì không có osgEarth | Thêm OSG 3.5.5 + build osgEarth 2.8 (mục 4) |
| 5 | Lỗi biên dịch osgQtQuick | osgEarth 2.8 chuyển class sang osgEarthUtil | Sửa include/namespace (mục 3) |
| 6 | `undefined symbol LogarithmicDepthBuffer::uninstall` | Thiếu `-losgEarthUtil` | Sửa `.pri`, xoá lib cũ để link lại |
| 7 | `libosgSim.so.145: cannot open` | Lib OSG không tìm thấy nhau | Copy vào `lib/librepilot-gcs`, `patchelf --set-rpath '$ORIGIN'` |
| 8 | `libgdal.so.34` thiếu | Máy người dùng chưa có GDAL runtime | `apt install libgdal34t64` |
| 9 | Options không có mục PFD | File `LibrePilot GCS.xml` hỏng | Đổi tên file cấu hình |
| 10 | Segfault `PfdQmlContext::modelFile()` khi lưu default settings | Context null khi QML lỗi | Kiểm tra null |
| 11 | PFD trắng, `Type PfdView unavailable` | Thiếu QtQuick.Controls 1 | `apt install qml-module-qtquick-controls` |
| 12 | `file not handled` với `.3ds`, `.png` | Thiếu `osgPlugins-3.5.5`, `osgdb_png` cần libpng12 | Đóng gói plugin + patchelf, build lại `osgdb_png` |
| 13 | `.earth` "file not handled" | Plugin osgEarth không tìm thấy lib lõi | `patchelf '$ORIGIN'` cho 53 plugin osgEarth |
| 14 | Plugin chỉ tìm thấy khi đặt `OSG_LIBRARY_PATH` tay | OSG tìm plugin theo `OSG_LIBRARY_PATH` | Đặt biến trong `main.cpp` |
| 15 | `context is not current`, Model/Earth View đen | `makeCurrentImplementation` không lấy lại context dùng chung | Mục 4.3 |
| 16 | Crash `createFramebufferObject` (shareGroup null) khi chuyển sang Model/Earth View | Không có context current sau traversal | Khôi phục context, fallback `makeCurrent(surface())` |
| 17 | Crash `QSGRenderer::renderScene` | OSG nhả context sau `renderingTraversals` | Lưu/khôi phục context trong `render()` |
| 18 | Hết crash nhưng view trống | Hướng thử "luôn tạo context riêng" làm OSG vẽ ngoài FBO | Quay lại dùng chung context (mục 4.3) |
| 19 | `Input/output error`, `getpwnam(root) failed` trong WSL giữa lúc `apt install` | Ổ C: chứa `ext4.vhdx` của distro hết chỗ | Chuyển distro sang ổ khác (`wsl --manage <distro> --move <thư mục>`), `wsl --shutdown`, `dpkg --configure -a`, cài lại gói bị cài dở |
| 20 | VM WSL tắt ngang khi build osgEarth, cuối file log toàn byte 0 | Build `-j6`, Windows hết bộ nhớ ảo ("Virtual Memory Minimum Too Low") vì C: gần đầy nên pagefile không lớn thêm được | Build `-j3`; xoá các file build ghi sau thời điểm VM tắt rồi build tiếp |
| 21 | Không có plugin osgEarth nào trong `lib64/` của bản cài osgEarth, bước 6.2 cũ không có gì để patch | osgEarth build từ source cài plugin vào `lib64/osgPlugins-3.5.5/` | `make gcs_bundle_osg` copy plugin từ thư mục đó (mục 6) |

Rút kinh nghiệm từ quá trình này: thêm log chẩn đoán trước khi đoán cách sửa, và chỉ kết luận "đã kiểm tra" sau khi dlopen/chạy thật từ bản giải nén mới.

## 9. Hạn chế còn lại

- Trang Welcome báo thiếu `QtQuick.XmlListModel`: chỉ ảnh hưởng hiển thị. Cài `qml-module-qtquick-xmllistmodel` để hết.
- Ảnh vệ tinh Google (`khms`) trả 404 vì API cũ. Các file `.earth` dùng readymap / ArcGIS cần Internet.
- Các plugin `osgPlugins-3.5.5` cho TIFF, JP2, GDAL, OGR và curl trong bản OSG build sẵn vẫn lệch ABI với 24.04, chưa build lại. Plugin osgEarth (kể cả driver GDAL của osgEarth) được build trên 24.04 nên không thuộc nhóm này.
- Trang Options của TelemetryMonitorGadget không mở được.
- Lỗi `TypeError` của QML khi thoát chương trình: vô hại.
- USB trên WSL2 (mục 7).
- Chưa có bản Windows. Hướng dẫn build Windows (MSYS2/MinGW) nằm ngoài nhánh này.

## 10. Việc nên làm tiếp

1. Xác nhận Model View và Earth View render đúng trên máy thật với bản build từ nhánh này.
2. Xong (2026-10-27): đóng gói bằng `make gcs_bundle_osg` (mục 6).
3. Build lại các plugin OSG bị lệch ABI (tiff, gdal, curl) từ source OSG 3.6.5 theo cách đã làm với `osgdb_png`, hoặc chuyển hẳn sang OSG 3.6.5 của apt.
4. Đưa bản nhị phân lên GitHub Releases.

## 11. Flight mode FollowMe với vision tracker qua UART

> Mô tả hiện hành: [docs/03-followme.md](docs/03-followme.md), cấu hình ở [docs/06-cai-dat-cau-hinh.md](docs/06-cai-dat-cau-hinh.md).

Nhánh `feature/visiontracker-followme`, tách từ `ubuntu24-qt515-osgearth` @ `70ba9764`.

### 11.1 Mục tiêu

Companion computer (camera + YOLO, project riêng) gửi vị trí bounding box của đối tượng qua UART. Trong flight mode **FollowMe**, FC tự giữ đối tượng ở giữa khung hình. Phi công chỉ dùng switch để vào hoặc thoát mode; stick roll, pitch, yaw bị bỏ qua. Ở `Pitch` với `ThrustSource` = `Stick` (mặc định) thì phi công giữ ga, các trường hợp khác ga cũng bị bỏ qua.

Phạm vi: multirotor, bay trong nhà, không GPS, camera gắn cố định nhìn về trước. Chưa giữ khoảng cách tới đối tượng.

### 11.2 Luật điều khiển (`flight/modules/ManualControl/followmehandler.c`)

| Trục | Lệnh gửi vào Stabilization | Tính từ |
|---|---|---|
| Yaw | `RATE` | `Kp·e + Kd·ω`, kẹp bởi `MaxYawRate`. `e` = phương vị của bóng (đã lọc và dự đoán) − yaw hiện tại, `ω` = tốc độ phương vị của bóng. |
| Thrust | `MANUAL` | `ElevationControl` = `Pitch` với `ThrustSource` = `Stick` (mặc định): đúng bằng cần ga. |
| Thrust | `ALTITUDEVARIO` | `Pitch` với `ThrustSource` = `AltitudeHold`: giữ độ cao. `Climb`: sai số dọc `e` = góc ngẩng của bóng − `CameraTilt`. Lấy `e + ElevationTd·ė`, trừ deadband, nhân `ElevationKp`, kẹp bởi `MaxClimbRate` và cửa sổ độ cao quanh lúc vào mode. Đổi tốc độ leo thành "ga ảo" bằng cách giải ngược đường cong vario của `altitudeloop.cpp`, ga ảo luôn ≥ 0,05 để không kích hoạt `CutThrustWhenZero`. |
| Roll | `ATTITUDE` = 0 | Giữ thân ngang. |
| Pitch | `ATTITUDE` | `Pitch` (mặc định): điểm đặt đi tới góc ngẩng của bóng − `CameraTilt` theo PD (`PitchKp`, `PitchKd`), kẹp bởi `MaxPitchRate`, `MaxPitch`. Chưa giữ khoảng cách khi bay tự do. `Climb`: 0. |

- Hướng của bóng: tia `[1, X·tan(HFOV/2), Y·tan(VFOV/2)]` xoay theo `CameraTilt`, rồi roll, pitch, yaw lúc chụp ảnh. `CameraTilt` dương là camera nhìn lên.
- Handler chạy 50 Hz, frame tới chậm hơn. Giữa hai frame, sai số yaw tính theo yaw hiện tại và vị trí bóng dự đoán (tối đa 0.5 s sau lúc chụp).
- Mất track (quá `TrackTimeout` không có frame nào có valid = 1 và confidence ≥ `MinConfidence`): yaw rate = 0, giữ độ cao. Sau `LostTimeout`, nếu `LostAction = Descend` thì hạ với `LostDescentRate`, không giới hạn bởi cửa sổ độ cao (tức là hạ cánh). Khi ga lấy từ cần thì ga vẫn theo cần, `LostAction` không có tác dụng.
- `FollowMeStatus` báo `State` (NoData / Lost / Tracking), các sai số, lệnh yaw rate, lệnh leo và độ cao so với lúc vào mode.

### 11.3 Giao thức UART

Đặc tả cho phía companion nằm ở `flight/modules/VisionTracker/PROTOCOL.md`. Tóm tắt: frame `A5 5A | id | len | payload | crc8` (CRC8 của UAVTalk). `0x01` TRACK (companion → FC), `0x81` FC_STATUS (FC → companion, 5 Hz).

Công cụ Python (không cần FC để thử parser):

- `python/visiontracker/vt_protocol.py`: encode/decode, dùng chung bảng CRC với FC.
- `python/visiontracker/vt_sim.py`: giả lập companion, gửi TRACK 20 Hz với mục tiêu dao động hình sin. Có `--static X Y`, `--drop EVERY:DURATION`, `--garbage PROB`, và in ra các FC_STATUS nhận được. Cần `pyserial`.

### 11.4 File thay đổi

| Nhóm | File |
|---|---|
| UAVO | `flightstatus.xml`, `flightmodesettings.xml` (thêm `FollowMe` vào cuối enum), `hwsettings.xml` (port `VisionTracker`, `PPM+VisionTracker`, `VisionTrackerSpeed`), `taskinfo.xml` (task `VisionTracker`), mới: `trackingdata.xml`, `followmesettings.xml`, `followmestatus.xml`; `UAVObjects.inc` của các board; `uavobjects.pro` của GCS. |
| Cổng UART | `pios_board_io.h/.c` (`PIOS_BOARD_IO_UART_VISIONTRACKER`), `revolution/firmware/pios_board.c` (Main, Flexi, Rcvr). |
| Module | `flight/modules/VisionTracker/` (`visiontracker.c`, `vtparser.c`, `inc/`), chỉ có trong `OPTMODULES` của Revolution. |
| Flight mode | `followmehandler.c`, `manualcontrol.c`, `inc/manualcontrol.h`. |
| An toàn | `armhandler.c`, `innerloop.c`, `outerloop.c`: khi FollowMe dùng vòng giữ độ cao (cần ga bị bỏ qua), ga thấp không làm tự disarm và không đặt lại các vòng điều khiển; khi ga lấy từ cần thì như Stabilized. `sanitycheck.c`: FollowMe chỉ hợp lệ khi firmware có module VisionTracker, khung là multirotor và slot đó không bật GPSAssist. |
| Hiển thị | `Notify/inc/sequences.h`, `libraries/notification.c`, `UAVOMavlinkBridge.c` (`CUSTOM_MODE_GUIDED`), `uavohottbridge.c`, GCS `uav.js` (PFD hiện "FOLLOW ME"), `configrevohwwidget.cpp` (mỗi lúc chỉ một cổng được chọn VisionTracker). |
| Test | `flight/tests/visiontracker/` (12 test của parser, gồm cả vector tạo bằng Python). |
| Build | `make/scripts/version-info.py`, `flight/make/unittest.mk` (xem 11.6). |

### 11.5 Cấu hình và nâng cấp

ID của `FlightStatus`, `FlightModeSettings`, `HwSettings` và `TaskInfo` đổi vì enum có thêm phần tử. Firmware và GCS phải cùng bản build. Quy trình:

1. Bằng GCS cũ: File → Export UAV Settings.
2. Flash firmware mới bằng GCS mới.
3. Import lại settings rồi kiểm tra lại các trang cấu hình.

Cấu hình FollowMe:

1. Hardware: chọn `VisionTracker` cho Main, Flexi hoặc Rcvr (`PPM+VisionTracker` nếu vẫn dùng PPM trên cổng Rcvr), rồi reboot board. Tốc độ mặc định là 115200; đổi `HwSettings.VisionTrackerSpeed` trong UAVObject Browser nếu cần (trang Hardware chưa có ô chọn tốc độ cho chức năng này).
2. Input → Flight Mode Switch Settings: gán `FollowMe` cho một vị trí switch, không bật Assisted Control cho vị trí đó.
3. `FollowMeSettings` (UAVObject Browser): đặt `CameraFOV` đúng với camera thật; giữ gain mặc định cho lần bay đầu.
4. Thử trên khung: giữ `ElevationControl` = `Pitch`, `ThrustSource` = `Stick`. Bay tự do: `ElevationControl` = `Climb`, và `AltitudeHoldSettings` phải đã được tinh chỉnh (`Climb` dùng vòng giữ độ cao của AltitudeVario).
5. Đặt `ManualControlSettings.FailsafeFlightModeSwitchPosition` về một vị trí an toàn. Nếu để -1 thì khi mất RC, drone vẫn ở FollowMe: nếu vòng giữ độ cao điều khiển ga thì tiếp tục bám theo, nếu ga lấy từ cần thì motor dừng (`FailsafeChannel.Throttle` mặc định là -1).

Không arm được khi switch đang ở FollowMe. Quy trình bay: arm và cất cánh ở chế độ Stabilized (hoặc AltitudeVario), hover ổn định rồi mới gạt sang FollowMe.

### 11.6 Kiểm tra đã làm (2026-10-30, WSL2 Ubuntu 24.04)

- `make ut_visiontracker`: 11/11 test pass.
- Firmware build không lỗi, không có warning mới: `fw_revolution`, `fw_revonano`, `fw_sparky2`, `fw_discoveryf4bare`, `fw_ccf3d`, `fw_spracingf3evo`, `fw_simposix`. Chỉ `fw_revolution` có module VisionTracker; các board còn lại có handler FollowMe nhưng sanity check chặn chọn mode này.
- Kích thước `fw_revolution`: text 280 744 byte. Phần thêm vào khoảng 3 KB flash (`followMeHandler` 1,4 KB, task VisionTracker 0,5 KB, parser 0,4 KB, phần còn lại là code UAVO) và khoảng 110 byte RAM tĩnh. Trên heap còn có buffer UART 160 byte (chỉ khi cổng được chọn), stack 512 byte của task và dữ liệu của 3 UAVO mới.
- Để build được firmware trên Ubuntu 24.04 phải sửa hai chỗ không liên quan tới FollowMe:
  - `make/scripts/version-info.py` (bản port sang Python 3 ở mục 3): `sha1()` dùng sentinel `''` khi đọc file nhị phân nên lặp vô hạn ở bước FWINFO; `get_hash_of_dirs()` mở file bằng mode `'rU'` (bị bỏ từ Python 3.11), lỗi bị nuốt nên hash UAVO được tính trên tập rỗng. Bản GCS build ngày 2026-10-27 vì vậy mang hash UAVO rỗng; build lại GCS để hash khớp với firmware.
  - `flight/make/unittest.mk`: gtest 1.7.0 (`make gtest_install`) sinh warning mới với GCC 13 và hỏng vì `-Werror`; tắt `-Werror` riêng cho `gtest-all.o`.
- Toolchain: `make arm_sdk_install` (GNU Arm 10.3-2021.10, cài vào `tools/`, không cần sudo) và `make gtest_install`.

Chưa làm (cần phần cứng): Mốc A (bench test cổng UART với `vt_sim.py`), Mốc B (tháo cánh, kiểm tra chiều lệnh, không tự disarm, các tình huống mất track), tích hợp với companion thật và bay thử. Danh sách bước chi tiết nằm ở kế hoạch thực hiện (giai đoạn 3–7). Test case kèm bước thực hiện và giá trị mong đợi: `testcases-followme.md` (Mốc A là nhóm UART, Mốc B là nhóm FM).

### 11.7 Hạn chế

- Không có giữ vị trí ngang (không GPS, chưa có optical flow), nên drone sẽ trôi theo gió và theo sai lệch trim. Bay trong không gian rộng, có dây giữ.
- `LostAction = Descend` hạ cánh rồi vẫn armed, motor quay ở `ThrustLimits.Min`. Phi công phải gạt ra khỏi FollowMe rồi disarm.
- Parser không quay lui: một frame bị cắt cụt làm mất thêm frame kế tiếp, frame sau đó mới nhận lại được.
- Độ trễ camera + YOLO được bù theo tuổi ảnh (`TrackingData.Age`, không có thì `CameraDelay`), nhưng khi bóng đổi hướng đột ngột FC vẫn chỉ biết sau đúng khoảng trễ đó.
