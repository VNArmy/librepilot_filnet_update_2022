# Bài báo: FollowMe‑Pitch

| File | Nội dung |
|---|---|
| [bai-bao.pdf](bai-bao.pdf) | Bản để đọc, hai cột, khổ A4, 8 trang |
| [bai-bao.md](bai-bao.md) | Bản nguồn, sửa ở đây rồi xuất lại PDF |
| [hinh/](hinh) | Hình và toàn bộ số liệu (`ket-qua.json`) |
| [sim/](sim) | Mô phỏng (`sim.c`), mô hình giải tích (`model.py`), thí nghiệm, vẽ hình, xuất PDF |

**Phạm vi:** chế độ FollowMe với `ElevationControl` = `Pitch`, bám đồng thời hai kênh: X (ngang) bằng yaw và Y (dọc) bằng pitch, cùng tương tác giữa hai kênh. Không xét `Climb`.

**Trạng thái:** mọi số liệu là mô phỏng, chạy trên `followmehandler.c` của nhánh `feature/visiontracker-followme` ngày 2026-12-25. Chưa có thực nghiệm trên board.

## Chạy lại

Cần `gcc`, Python có `numpy` và `matplotlib`, Node.js và Chrome. Header UAVObject phải được sinh trước (có sẵn sau khi build firmware). Trong thư mục `sim/`:

```bash
sh build.sh _build                               # biên dịch với followmehandler.c hiện tại
python experiments.py _build/sim                 # khoảng 15 s, ghi hinh/ket-qua.json
python plots.py _build/data.pkl ../hinh          # vẽ hình 3 đến 9 (hình 1, 2 là SVG viết tay)

npm install --prefix _build katex marked
node make_pdf.mjs _build _build/p.html           # rồi in _build/p.html ra PDF bằng Chrome
```

Trên Windows dùng `_build/sim.exe`. Đổi luật điều khiển hoặc giá trị mặc định thì chạy lại, rồi sửa số trong `bai-bao.md` cho khớp `ket-qua.json`: số trong bài **không** tự cập nhật.
