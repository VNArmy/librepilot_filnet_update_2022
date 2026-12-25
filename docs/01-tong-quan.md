# 1. Tổng quan hệ thống

[← Mục lục](README.md) · Tiếp theo: [Kiến trúc firmware](02-kien-truc-firmware.md)

Dự án là một fork của [LibrePilot](https://www.librepilot.org), thêm flight mode **FollowMe**: quad tự xoay để giữ một vật (hiện là quả bóng bay) ở giữa ảnh của camera gắn cố định trên khung.

## 1.1 Các thành phần

```mermaid
flowchart LR
    CAM[Camera OV5647] -->|ảnh 640x480| PI
    subgraph PI[Raspberry Pi 4B]
        BY[BalloonYolo<br/>YOLO + bám template]
    end
    BY -->|UART: TRACK 0x01| VT
    VT -->|UART: FC_STATUS 0x81, 5 Hz| BY
    subgraph FC[Flight controller]
        VT[Module VisionTracker] --> FM[Flight mode FollowMe]
        FM --> ST[Stabilization] --> ACT[Actuator]
    end
    ACT --> MOT[ESC và motor]
    RC[Bộ phát RC] -->|S.Bus hoặc PPM| FC
    GCS[GCS trên máy tính] <-->|USB hoặc HC-05: UAVTalk| FC
    WEB[Trình duyệt] <-->|HTTP 8080| BY
```

| Thành phần | Vai trò | Mã nguồn |
|---|---|---|
| **BalloonYolo** | Tìm và bám bóng trên Raspberry Pi, gửi vị trí bóng cho FC | Repo riêng, thư mục `BalloonYolo` cạnh repo này; tài liệu ở `BalloonYolo/docs/` |
| **Firmware** | Chạy trên FC (Revolution hoặc Omnibus F4 V3), đổi vị trí bóng thành lệnh điều khiển | [`flight/`](../flight) |
| **GCS** | Cấu hình, nạp firmware, xem dữ liệu, ghi log | [`ground/gcs/`](../ground/gcs) |
| **UAVObject** | Định nghĩa dữ liệu dùng chung cho firmware và GCS | [`shared/uavobjectdefinition/`](../shared/uavobjectdefinition) |
| **Công cụ Python** | Mã hoá giao thức và giả lập companion để thử trên bàn | [`python/visiontracker/`](../python/visiontracker) |

Companion chỉ báo "vật ở đâu trong ảnh". Mọi quyết định điều khiển nằm trên FC, nên khi Pi treo hoặc tuột dây thì FC tự nhận ra (xem [mất mục tiêu](03-followme.md#36-mất-mục-tiêu)).

## 1.2 FollowMe làm được gì

| Khả năng | Có |
|---|---|
| Xoay yaw đưa vật về giữa ảnh theo chiều ngang | Có |
| Chiều dọc: nghiêng pitch (`Pitch`, mặc định) hoặc leo/hạ (`Climb`) | Có, chọn một |
| Giữ khoảng cách khi vật đi ra xa | **Chưa** |
| Giữ vị trí ngang (chống trôi theo gió) | **Không**: không dùng GPS hay optical flow |
| Khung không phải multirotor | **Không**: sanity check chặn |

Mục tiêu cuối là quad bay theo khi vật ra xa. Hiện dự án tập trung vào bám mượt ở chế độ `Pitch` trên khung thử; giữ khoảng cách làm sau.

## 1.3 Giới hạn cần biết trước khi dùng

1. **Chưa có cấu hình nào sẵn sàng để bay tự do trên Omnibus F4 V3.** `Pitch` làm quad lao tới hoặc lùi ra xa. `Climb` cần cảm biến độ cao, mà firmware Omnibus hiện không bật driver baro. Chi tiết: [Omnibus không có baro](05-phan-cung-dau-day.md#53-omnibus-f4-v3-không-có-baro).
2. Bản code hiện tại (`ThrustSource`, bù độ trễ, bộ lọc) mới được mô phỏng và build, **chưa nạp vào board**.
3. Nhóm test bay (FLT) chưa chạy lần nào.

Bảng trạng thái đầy đủ ở [mục lục](README.md#trạng-thái).

## 1.4 Các nhánh git

| Nhánh | Nội dung |
|---|---|
| `master` | Bản gốc của fork (Qt 5.15, OSG) |
| `ubuntu24-qt515-osgearth` | GCS và firmware build được trên Ubuntu 24.04 / WSL2 |
| `feature/visiontracker-followme` | Tách từ nhánh trên; thêm FollowMe, VisionTracker và target Omnibus F4 V3. **Nhánh phát triển chính, tài liệu này viết theo nhánh này** |
| `windows-msys2-ucrt64` | Tách từ `feature/visiontracker-followme` ở `9abea011f`; build GCS chạy trực tiếp trên Windows 10. Chưa có target Omnibus (không cần để chạy GCS) |

Hai nhánh cuối dùng chung định nghĩa UAVObject. Đổi file XML ở nhánh FollowMe thì phải chép sang nhánh Windows rồi build lại GCS, xem [quy trình đổi UAVObject](09-huong-dan-phat-trien.md#91-đổi-hoặc-thêm-uavobject).
