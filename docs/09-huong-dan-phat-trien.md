# 9. Hướng dẫn phát triển

[← Mục lục](README.md) · Trước: [Xử lý sự cố](08-xu-ly-su-co.md)

## 9.1 Đổi hoặc thêm UAVObject

1. Sửa hoặc thêm file trong [`shared/uavobjectdefinition/`](../shared/uavobjectdefinition). Thêm lựa chọn enum thì đặt **cuối danh sách**, để các giá trị cũ không đổi số.
2. Object mới: thêm vào `UAVObjects.inc` của các board dùng nó và vào [`uavobjects.pro`](../ground/gcs/src/plugins/uavobjects/uavobjects.pro) của GCS.
3. Kiểm tra: `make uavobjects_test`.
4. Build lại firmware **và** GCS.
5. Chép XML sang nhánh `windows-msys2-ucrt64` nếu dùng GCS Windows.
6. Cập nhật bảng ở [trang 3](03-followme.md#37-followmesettings), và ghi vào `progress.md` rằng ID đã đổi.

Đổi định nghĩa làm đổi ID. Settings đã lưu của object đó về mặc định, nên phải báo cho người vận hành.

`FlightStatus.FlightMode` còn được dùng theo **số thứ tự** ở hai nơi ngoài firmware: `FC_STATUS` gửi cho companion và danh sách `FLIGHTMODE_NAMES` trong `vt_link.py` của BalloonYolo.

## 9.2 Đổi giao thức với companion

Các chỗ phải sửa cùng nhau:

| File | Nội dung |
|---|---|
| [`PROTOCOL.md`](../flight/modules/VisionTracker/PROTOCOL.md) | Đặc tả |
| [`vtprotocol.h`](../flight/modules/VisionTracker/inc/vtprotocol.h), [`vtparser.c`](../flight/modules/VisionTracker/vtparser.c) | Phía FC |
| [`vt_protocol.py`](../python/visiontracker/vt_protocol.py) | Bản Python gốc |
| `BalloonYolo/vt_protocol.py` | **Bản sao**, phải giống hệt bản trên |
| [`unittest.cpp`](../flight/tests/visiontracker/unittest.cpp) | Test, có vector sinh từ Python |

Giữ tương thích: chỉ **thêm trường vào cuối** payload. FC bỏ qua byte thừa và từ chối TRACK ngắn hơn 16 byte. Payload tối đa 32 byte.

Kiểm tra: `make ut_visiontracker_run`, rồi test UT-02 đến UT-04.

## 9.3 Sửa luật điều khiển FollowMe

- Mọi logic nằm trong `followMeHandler()`; giữ biến trạng thái trong `followMeState_t` để được đặt lại khi vào mode.
- Handler phải chạy đúng khi chưa arm và khi chưa có dữ liệu.
- Nếu đổi cách lấy ga, xem lại ba chỗ xử lý ga thấp: `armhandler.c`, `innerloop.c`, `outerloop.c` ([2.4](02-kien-truc-firmware.md#24-những-chỗ-followme-chạm-vào-code-có-sẵn)).
- So đầu ra với bản trước cho những chế độ không định đổi. Hai lần sửa gần nhất đều làm vậy với hàng trăm nghìn bước ngẫu nhiên.
- Đánh giá theo mục tiêu của dự án: quad có giữ được vật, và sau này là giữ khoảng cách, chứ không chỉ sai số góc.
- Ghi rõ kết quả nào là mô phỏng, kết quả nào đo trên board.

## 9.4 Thêm cổng VisionTracker cho board khác

Lấy Revolution làm mẫu:

1. `HwSettings`: thêm `VisionTracker` vào enum cổng của board, và vào `limits` để ẩn ở board không hỗ trợ.
2. `pios_board.c` của board: thêm dòng `PIOS_BOARD_IO_UART_VISIONTRACKER` vào bảng chức năng cổng.
3. Makefile của board: `OPTMODULES += VisionTracker`.
4. `UAVObjects.inc` của board: `trackingdata`, `followmesettings`, `followmestatus`.
5. GCS: xử lý "chỉ một cổng" như trong `configrevohwwidget.cpp`.

Thiếu bước 3 thì vẫn build được nhưng sanity check chặn FollowMe.

## 9.5 Thêm board mới

[`omnibusf4v3`](../flight/targets/boards/omnibusf4v3) là ví dụ gần nhất, tách từ `revolution`:

- `board-info.mk`: MCU, board ID, bản đồ flash.
- `board_hw_defs.c`: chân, timer, UART, SPI, LED.
- `firmware/`: Makefile, `pios_board.c`, `inc/pios_config.h` (bật tắt driver), `UAVObjects.inc`.
- Thêm tên board vào `ALL_BOARDS` trong [`flight/Makefile`](../flight/Makefile).

Kiểm tra kỹ hai điều từng gây lỗi trên Omnibus: số timer của servo output không vượt `PIOS_SERVO_BANKS`, và các cảm biến mà flight mode cần thật sự có driver được bật.

> Bảng chân của Omnibus F4 V3 đã thử trên phần cứng. Không đổi chân, USART hay mạch đảo dựa trên sơ đồ mạch hoặc nguồn khác khi chưa hỏi chủ dự án.

## 9.6 Quy trình test

Thứ tự: `UT → BLD → CFG → UART → FM → INT → FLT`. Chỉ sang nhóm sau khi mọi test P1 của nhóm trước đạt. Nhóm `REG` chạy trước khi merge.

| Sửa gì | Tối thiểu phải chạy |
|---|---|
| Parser, giao thức | UT-01 đến UT-04, UART-01, UART-03, UART-04 |
| `followmehandler.c` | BLD-01, nhóm FM liên quan |
| `armhandler.c`, vòng Stabilization | FM-22, FM-23, FM-26, FM-29, REG-05 |
| UAVObject | BLD-03, CFG-01, CFG-10 |
| Chân hoặc cổng của board | UART-00, UART-12 (Omnibus), REG-03 |

Tính năng mới thì thêm test vào [`testcases-followme.md`](../testcases-followme.md), gồm bước, giá trị mong đợi và mức ưu tiên.

## 9.7 Tài liệu và nhật ký

| File | Ghi gì |
|---|---|
| `docs/` | Trạng thái **hiện tại**. Sửa cùng lúc với code |
| [`progress.md`](../progress.md) | Nhật ký: ngày, đã làm gì, quyết định, giả định, việc tiếp theo, vấn đề còn mở. Mục mới nhất trên cùng |
| `spec/` | Spec của tính năng sắp làm, mỗi spec một file `.md`, có `README.md` làm mục lục. Chưa có spec nào |
| [`testcases-followme.md`](../testcases-followme.md) | Test case và bảng kết quả |

Khi nhật ký và `docs/` khác nhau, tin code trước, rồi sửa `docs/`.
