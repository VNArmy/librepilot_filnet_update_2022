# 7. Vận hành và an toàn

[← Mục lục](README.md) · Trước: [Cài đặt và cấu hình](06-cai-dat-cau-hinh.md) · Tiếp theo: [Xử lý sự cố](08-xu-ly-su-co.md)

Có ba mức thử. Đạt mức trước rồi mới sang mức sau.

| Mức | Cánh | Điều kiện để bắt đầu |
|---|---|---|
| A. Trên bàn | **Tháo hết** | Đã xong [trang 6](06-cai-dat-cau-hinh.md) |
| B. Trên khung | Chỉ lắp sau khi FM-29 đạt lúc tháo cánh | Test P1 của nhóm CFG, UART, FM, và INT-01 đạt |
| C. Bay tự do | Lắp | Mọi test P1 trước nhóm FLT đạt; board **có baro** |

Test nằm trong [`testcases-followme.md`](../testcases-followme.md). **Chưa ai chạy mức C.**

## 7.1 Arm và disarm

- Không arm được khi switch đang ở FollowMe. Arm ở Pos1 (Stabilized), cần ga ở min.
- Arm bằng công tắc chỉ bắt lúc **gạt** từ OFF sang ON, và ga phải ở min suốt khoảng 1 s. Nếu bị từ chối, để công tắc ở ON không có tác dụng: gạt OFF rồi ON lại.
- Không arm được khi có alarm Critical trở lên (trừ GPS và Telemetry).
- Disarm: gạt công tắc arm về OFF, có tác dụng sau khoảng 1 s, kể cả khi đang ở FollowMe (test FM-23, chưa ghi kết quả).
- Tự disarm: để ga min quá `FlightModeSettings.ArmedTimeout` (30 s). Trong FollowMe điều này **chỉ** xảy ra khi ga lấy từ cần (`Pitch` + `Stick`).
- Dùng GCS Control thì "cần ga" là cần trên màn hình GCS; bộ phát RC không còn tác dụng, kể cả failsafe của nó.

## 7.2 Mức B: trên khung

Cấu hình: `ElevationControl` = `Pitch`, `ThrustSource` = `Stick`.

1. Khung cố định chắc, không ai ở trong mặt phẳng cánh. Một người luôn cầm bộ phát.
2. Bật Pi, mở web của BalloonYolo, đợi trạng thái `TRACKING` đúng quả bóng.
3. Arm ở Pos1, ga min.
4. Gạt sang Pos3. Kiểm tra `FollowMeStatus.State` = Tracking.
5. Đưa ga lên **từ từ**. Ở ga min motor đứng yên, quad không xoay và không nghiêng; đó là đúng thiết kế.
6. Giữ ga cố định, di chuyển bóng chậm. Bóng sang phải thì quad quay phải; bóng lên cao thì mũi ngẩng lên. **Ngược chiều thì hạ ga ngay.**
7. Che bóng rồi bỏ ra: quad ngừng quay và giữ góc nghiêng khoảng 2 s, sau đó mới về ngang. Đó là đúng thiết kế (`PitchHoldTime`).
8. Kết thúc: ga về min, disarm, rồi mới lại gần.

Không dùng `Climb` hay `ThrustSource` = `AltitudeHold` trên khung: khung không cho lên xuống nên vòng độ cao đẩy ga tới giới hạn (0,9 hoặc 0,2).

Trước khi bật lại bộ phát sau khi mất sóng, đưa cần ga về min. Quad có thể vẫn đang armed và motor quay lại ngay.

## 7.3 Mức C: bay tự do

> Chỉ với board có baro và `ElevationControl` = `Climb`. Không làm bước này với Omnibus F4 V3 ở trạng thái hiện tại.

### Kiểm tra trước mỗi buổi

- [ ] `ElevationControl` = `Climb`, `LostAction` = `Hover` (mở UAVObject Browser để xem, đừng đoán)
- [ ] Quad giữ độ cao trong ±0,3 m ở Pos2 (FLT-01)
- [ ] INT-01 đạt: chiều trục ảnh đúng. **Sai chiều thì quad quay ra xa mục tiêu**
- [ ] Failsafe đã chọn và thử (FM-24)
- [ ] `AltitudeWindow.Climb` hợp với trần nhà; mặc định 3 m là quá cao trong nhà
- [ ] Không gian tối thiểu 6 × 6 m, có dây giữ ngắn hơn khoảng cách tới vật cản
- [ ] Người cầm bóng đứng ngoài tầm dây giữ
- [ ] Pin đầy, GCS đang ghi log
- [ ] Một phi công cầm bộ phát suốt buổi

### Trình tự

1. Arm ở Pos1, cất cánh, hover ở 1–1,5 m.
2. Đưa ga về **giữa**, gạt Pos2, đợi ổn định.
3. Gạt Pos3. Quad sẽ trôi ngang theo gió: không có giữ vị trí.
4. Thoát: ga ở **giữa**, gạt về **Pos2**.

> Không thoát FollowMe về Pos1. Ở Pos1 ga theo cần ngay lập tức; cần đang thấp thì quad rơi.

## 7.4 Khi có chuyện

| Tình huống | Quad làm gì | Phi công làm gì |
|---|---|---|
| Mất bóng, hoặc Pi/UART hỏng | Ngừng quay. `Climb`: thân ngang, giữ độ cao. `Pitch`: **giữ góc nghiêng** thêm `PitchHoldTime` (2 s) rồi về ngang; `Stick`: ga vẫn theo cần | Đợi bám lại, hoặc thoát như 7.3. Trên khung: hạ ga nếu cần dừng ngay |
| Tracker bám nhầm vật khác | Bám theo vật đó, FC không biết là sai | Thoát ngay |
| `LostAction` = `Descend` đã chạm đất | Vẫn armed, motor quay ở mức thấp | Disarm ngay |
| Mất RC | Theo [bảng failsafe](06-cai-dat-cau-hinh.md#65-failsafe-khi-mất-rc) | Đưa ga về vị trí an toàn trước khi bật lại bộ phát |
| Bất thường khác | | Trên khung: ga min rồi disarm. Đang bay: thoát về Pos2 rồi hạ cánh |

## 7.5 Sau buổi thử

Lưu log `.opl`, ghi firmware, board, `FollowMeSettings` và kết quả vào bảng mục 10 của `testcases-followme.md`, rồi thêm mục vào [`progress.md`](../progress.md).
