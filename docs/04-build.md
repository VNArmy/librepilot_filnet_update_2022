# 4. Build

[← Mục lục](README.md) · Trước: [FollowMe](03-followme.md) · Tiếp theo: [Phần cứng](05-phan-cung-dau-day.md)

| Muốn build | Nền tảng đã dùng | Nhánh |
|---|---|---|
| Firmware, unit test | Ubuntu 24.04 / WSL2 | `feature/visiontracker-followme` |
| GCS cho Linux | Ubuntu 24.04 / WSL2 | `feature/visiontracker-followme` |
| GCS cho Windows | Windows 10, MSYS2 UCRT64 | `windows-msys2-ucrt64` |

> Firmware và GCS phải build từ cùng một bộ file trong `shared/uavobjectdefinition/`. Khác nhau thì GCS không đọc được những object đã đổi.

Phần Windows trong `CONTRIBUTING.md` là của upstream và đã lỗi thời; dùng [mục 4.4](#44-gcs-trên-windows-10).

## 4.1 Chuẩn bị Ubuntu 24.04 / WSL2

```bash
git clone -b feature/visiontracker-followme https://github.com/VNArmy/librepilot_filnet_update_2022.git
cd librepilot_filnet_update_2022

# build gọi cứng python2, mà 24.04 không còn
sudo ln -sf /usr/bin/python3 /usr/local/bin/python2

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

- Trên WSL2, build trong hệ thống file của distro (ví dụ `~/librepilot`), không build trên `/mnt/<ổ>`.
- Máy 16 GB RAM: dùng `-j3`. `-j6` từng làm VM WSL tắt ngang vì hết bộ nhớ ảo.

## 4.2 Firmware và unit test

Cài công cụ một lần, vào thư mục `tools/`, không cần sudo:

```bash
make arm_sdk_install     # GNU Arm 10.3-2021.10
make gtest_install       # chỉ cần cho unit test
```

Build:

```bash
make fw_omnibusf4v3      # Omnibus F4 V3
make fw_revolution       # Revolution
```

Kết quả: `build/firmware/fw_<board>/fw_<board>.opfw`, là file nạp bằng GCS.

| Lệnh | Tác dụng |
|---|---|
| `make ut_visiontracker_run` | 12 test của parser UART |
| `make all_ut_run` | Mọi unit test |
| `make fw_<board>_clean` | Xoá kết quả build của một board |
| `make fw_<board> V=1` | Hiện lệnh biên dịch đầy đủ |
| `make help` | Danh sách target |

Chỉ `fw_omnibusf4v3` và `fw_revolution` có module VisionTracker. Các board khác vẫn build được, nhưng chọn FollowMe thì sanity check chặn arm. Omnibus không có target bootloader riêng (`bl_`, `bu_`, `ef_`), vì nó dùng bootloader của Revolution.

## 4.3 GCS trên Ubuntu 24.04

GCS cần OpenSceneGraph (OSG) và osgEarth cho phần 3D. Có hai cách:

**Không có 3D** (nhanh, đủ để cấu hình và theo dõi):

```bash
make GCS_WITH_OSG=0 GCS_WITH_OSGEARTH=0 gcs_qmake
make GCS_WITH_OSG=0 GCS_WITH_OSGEARTH=0 -j3 gcs
```

**Có 3D.** Đặt trước hai thư mục đúng tên, vì Makefile tìm theo tên:

- `tools/osg-3.5.5-linux-x64`: bản dựng sẵn của LibrePilot.
- `tools/osgearth-2.8-linux-x64`: phải build từ source, bản dựng sẵn không chạy trên 24.04.

Lệnh tải và build hai thư viện này ở mục 4 của [`progress.md`](../progress.md). Sau đó:

```bash
export LD_LIBRARY_PATH=$PWD/tools/osg-3.5.5-linux-x64/lib64:$PWD/tools/osgearth-2.8-linux-x64/lib64
make gcs_qmake
make -j3 gcs
```

Kết quả: `build/librepilot-gcs_release/{bin,lib,share}`. Đổi tuỳ chọn OSG thì chạy lại `gcs_qmake`.

**Đóng gói** thành file nén chạy độc lập (có 3D):

```bash
make gcs_bundle_osg
# build/librepilot-gcs_release/librepilot-gcs-with-osgearth-linux-x86_64.tar.gz
```

Commit trước khi đóng gói, nếu không nhãn phiên bản sẽ có `-dirty`. Danh sách gói runtime cho máy người dùng và cách kiểm tra gói ở mục 6 và 7 của [`progress.md`](../progress.md).

**USB trên Linux** cần quyền truy cập HID:

```bash
sudo cp package/linux/45-uav.rules /etc/udev/rules.d/
sudo udevadm control --reload-rules && sudo udevadm trigger
```

WSL2 với kernel mặc định không nối được board qua USB, kể cả khi `usbipd` đã gắn thiết bị. Dùng GCS Windows, Ubuntu máy thật hoặc VirtualBox.

## 4.4 GCS trên Windows 10

Code cho Windows chỉ có ở nhánh `windows-msys2-ucrt64`. Dùng một worktree riêng, **không** build trong checkout đã build Linux: `make` sẽ dùng nhầm Makefile cũ.

```bash
git worktree add <thư mục riêng> windows-msys2-ucrt64
```

Cài MSYS2, mở terminal **MSYS2 UCRT64** (không dùng Git Bash hay PowerShell):

```bash
pacman -S --needed git unzip \
  mingw-w64-ucrt-x86_64-{gcc,make,pkgconf,ntldd,python} \
  mingw-w64-ucrt-x86_64-qt5-{base,declarative,svg,serialport,multimedia,script,xmlpatterns,quickcontrols,imageformats,translations,tools} \
  mingw-w64-ucrt-x86_64-{SDL,openssl,OpenSceneGraph,osgearth}

cd <thư mục riêng>
mingw32-make GCS_WITH_GSTREAMER=0 gcs_qmake
mingw32-make GCS_WITH_GSTREAMER=0 -j3 gcs
```

- Chạy `build/librepilot-gcs_release/bin/librepilot-gcs.exe`, không cần MSYS2 trong `PATH`. Ghi log: thêm `-log gcs.log`.
- Trước khi build, bảo đảm các file XML trong `shared/uavobjectdefinition/` giống bản dùng để build firmware.
- Chưa kiểm tra: hiển thị 3D bằng mắt, nạp firmware từ bản Windows, installer. GStreamer (video) đang tắt.
- Lý do của từng thay đổi mã nguồn: mục 12 của `progress.md` **trên nhánh `windows-msys2-ucrt64`**.

## 4.5 Lỗi build hay gặp

| Triệu chứng | Nguyên nhân | Sửa |
|---|---|---|
| `python2: not found` | Thiếu shim | Tạo liên kết `python2` ở mục 4.1 |
| VM WSL tắt giữa chừng, log kết thúc bằng byte 0 | Hết bộ nhớ ảo | `-j3`; xoá các file build ghi dở rồi build tiếp |
| `Input/output error` trong WSL | Ổ chứa `ext4.vhdx` đầy | Dọn ổ hoặc `wsl --manage <distro> --move <thư mục>` |
| `libUtils.so.1: cannot open shared object` | Chỉ chép `bin/` | Chép đủ `bin`, `lib`, `share` |
| `undefined symbol LogarithmicDepthBuffer::uninstall` | Còn lib cũ | Xoá `libGCSOsgEarth.so*` trong thư mục build rồi link lại |
| PFD trắng, `Type PfdView unavailable` | Thiếu QtQuick.Controls 1 | `apt install qml-module-qtquick-controls` |
| Windows: `g++` thoát mã 1 không báo gì | Chạy ngoài terminal UCRT64 | Dùng terminal MSYS2 UCRT64 |

Danh sách đầy đủ ở mục 8 của [`progress.md`](../progress.md).
