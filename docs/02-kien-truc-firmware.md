# 2. Kiến trúc firmware

[← Mục lục](README.md) · Trước: [Tổng quan](01-tong-quan.md) · Tiếp theo: [FollowMe](03-followme.md)

Trang này chỉ nói phần LibrePilot cần biết để hiểu và sửa FollowMe.

## 2.1 Cây thư mục

| Thư mục | Nội dung |
|---|---|
| [`flight/modules/`](../flight/modules) | Các module, mỗi module một thư mục |
| [`flight/libraries/`](../flight/libraries) | Thư viện chung: `sanitycheck.c`, PID, toán |
| [`flight/pios/`](../flight/pios) | PiOS: lớp phần cứng (UART, SPI, timer, cảm biến) |
| [`flight/targets/boards/`](../flight/targets/boards) | Mỗi board một thư mục: chân, timer, danh sách module |
| [`flight/tests/`](../flight/tests) | Unit test chạy trên máy tính |
| [`shared/uavobjectdefinition/`](../shared/uavobjectdefinition) | File XML định nghĩa UAVObject |
| [`ground/gcs/src/plugins/`](../ground/gcs/src/plugins) | GCS, chia theo plugin |
| [`make/`](../make) | Makefile dùng chung, script cài công cụ |

## 2.2 Ba khái niệm chính

**Module.** Một khối chức năng chạy trong task FreeRTOS hoặc callback, đăng ký bằng `MODULE_INITCALL`. Board chọn module trong Makefile của nó: `MODULES` luôn chạy; `OPTMODULES` được biên dịch vào nhưng tự quyết định có chạy không. `VisionTracker` nằm trong `OPTMODULES`: nó chỉ chạy khi có một cổng được đặt là `VisionTracker`. Makefile cũng sinh macro `HAS_<TÊN>_MODULE` để code khác biết firmware có module đó.

**UAVObject.** Dữ liệu dùng chung giữa các module, định nghĩa bằng XML. Lúc build, `uavobjgenerator` sinh code C cho firmware, C++ cho GCS và Python. Object có `settings="true"` được lưu vào flash. **ID của object tính từ định nghĩa của nó**: đổi trường hay enum thì ID đổi, firmware và GCS khác bản sẽ không hiểu nhau ở object đó.

**UAVTalk.** Giao thức gửi UAVObject giữa FC và GCS. Giao thức với companion là một giao thức khác, nhỏ hơn, chỉ dùng chung thuật toán CRC; đặc tả ở [`PROTOCOL.md`](../flight/modules/VisionTracker/PROTOCOL.md).

## 2.3 Đường đi của dữ liệu FollowMe

```mermaid
flowchart TD
    U[UART] -->|byte| P["vt_parser_feed()<br/>vtparser.c"]
    P -->|frame đúng CRC| T["handleFrame()<br/>visiontracker.c"]
    T -->|TrackingData| H["followMeHandler()<br/>followmehandler.c, 50 Hz"]
    A[AttitudeState] --> H
    PS[PositionState.Down] --> H
    S[FollowMeSettings] --> H
    M[ManualControlCommand.Thrust] -.->|chỉ khi ThrustSource = Stick| H
    H -->|StabilizationDesired| O["outerloop.c<br/>góc và độ cao"]
    O -->|RateDesired| I["innerloop.c<br/>tốc độ góc"]
    I -->|ActuatorDesired| X[Actuator, mixer] --> MO[Motor]
    H -->|FollowMeStatus| G[GCS và FC_STATUS]
```

- Task `VisionTracker` đọc UART theo cụm 16 byte, chờ tối đa 10 ms mỗi lần, và gửi `FC_STATUS` mỗi 200 ms.
- `followMeHandler()` chỉ được `manualcontrol.c` gọi khi `FlightStatus.FlightMode` = FollowMe. Ngoài mode đó `FollowMeStatus` giữ giá trị cũ, nên `NoData` lúc đang ở Stabilized là bình thường.
- FollowMe chạy cả khi chưa arm. Nhờ vậy phần lớn test đọc được lệnh trên GCS mà motor không quay.
- FollowMe đi thẳng vào Stabilization, không dùng PathFollower hay PathPlanner.

## 2.4 Những chỗ FollowMe chạm vào code có sẵn

| File | Thay đổi | Vì sao |
|---|---|---|
| [`manualcontrol.c`](../flight/modules/ManualControl/manualcontrol.c) | Thêm `handler_FOLLOWME` | Gắn handler vào flight mode |
| [`armhandler.c`](../flight/modules/ManualControl/armhandler.c) | Không tự disarm do ga thấp | Khi vòng độ cao điều khiển ga, phi công có thể để cần ga ở min |
| [`innerloop.c`](../flight/modules/Stabilization/innerloop.c), [`outerloop.c`](../flight/modules/Stabilization/outerloop.c) | Không khởi tạo lại các vòng điều khiển do ga thấp | Nếu không, tích phân luôn bằng 0 và quad không xoay nổi |
| [`sanitycheck.c`](../flight/libraries/sanitycheck.c) | Chỉ cho chọn FollowMe khi: firmware có module VisionTracker, khung là multirotor, slot đó không bật GPSAssist | Chặn arm với cấu hình sai |
| [`pios_board_io.c`](../flight/pios/common/pios_board_io.c), `pios_board.c` của hai board | Chức năng cổng `VisionTracker` | Chọn được cổng trên trang Hardware |
| [`telemetry.c`](../flight/modules/Telemetry/telemetry.c) | Luôn đặt `TelemetrySpeed` cho UART | Trước đó UART giữ 9600 nếu USB đã nối lúc khởi động |
| [`configrevohwwidget.cpp`](../ground/gcs/src/plugins/config/configrevohwwidget.cpp) | Mỗi lúc chỉ một cổng là `VisionTracker` | Module chỉ dùng một cổng |
| [`uav.js`](../ground/gcs/src/share/qml/js/uav.js) | PFD hiện `FOLLOW ME` | Hiển thị |

Hai ngoại lệ về ga thấp chỉ áp dụng khi FollowMe dùng vòng độ cao (`StabilizationMode.Thrust` = AltitudeVario). Khi ga lấy từ cần thì mọi thứ giống Stabilized.
