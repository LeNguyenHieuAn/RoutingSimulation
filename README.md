# RoutingSimulation — Mô phỏng Router và Định tuyến (C++20)

> **Bài tập tổng hợp môn Lập trình hướng đối tượng (C++)** — Mã học phần `12522151`  
> Học viện Kỹ thuật Quân sự · Lớp `CNTT3, CNTT4 K61` · Nhóm `11`

Ứng dụng dòng lệnh (CLI) mô phỏng hoạt động định tuyến tầng mạng (**Layer 3**) bằng C++20 thuần STL: quản lý topo mạng, trạng thái liên kết hai đầu, bảng định tuyến tĩnh/động, chuyển đổi chiến lược tìm đường khi đang chạy (**Static**, **BFS**, **Dijkstra**), truyền gói tin đa chặng kèm TTL, tự động hội tụ lại khi đứt liên kết và ghi nhật ký thời gian thực.

---

## Tính năng chính

- **Mô hình hóa 3 tầng tách biệt (`core`, `routing`, `management`):**
  - **Core:** `Router`, `Interface`, `Route`, `RoutingTable`, `Packet` (đóng gói invariant, quản lý vòng đời bằng `std::unique_ptr`, `std::shared_ptr`, `std::weak_ptr` chống tham chiếu vòng).
  - **Routing:** `RoutingStrategy` (trừu tượng), `StaticRouting`, `ShortestPathRouting` (BFS ít chặng nhất), `CostBasedRouting` (Dijkstra chi phí thấp nhất) và `StrategyFactory` (hỗ trợ chuyển đổi nóng `bfs` / `dijkstra` / `static` lúc chạy).
  - **Management & CLI:** `Administrator` (Facade điều phối), `CsvTopologyStorage` (đọc/ghi CSV hỗ trợ CRLF, comment `#`, lọc dòng bẩn), `TextLogger` (ghi log sự kiện kèm dấu thời gian C++20 `<chrono>`/`<format>`) và hệ thống ngoại lệ (`NoRouteException`, `InterfaceDownException`).
- **Quy tắc định tuyến thực tế:** Ưu tiên tuyến tĩnh (**Static Route**) trước tuyến động (**Dynamic Route**), tự động đồng bộ trạng thái `UP`/`DOWN` hai đầu kết nối (`weak_ptr`), phát hiện vòng lặp bằng TTL và tự động hội tụ lại mạng (`convergeNetwork`) khi gặp cổng lỗi (tối đa 3 lần thử lại).
- **Biên dịch nghiêm ngặt:** Không phụ thuộc thư viện ngoài (100% STL), biên dịch sạch **0 cảnh báo** với `-pedantic -Wall -Wextra -Wshadow -Wconversion -Wnon-virtual-dtor -Werror`.

---

## Cấu trúc thư mục

```text
RoutingSimulation/
├── CMakeLists.txt                   # Cấu hình build C++20 (Debug/Release & test_app)
├── data/
│   ├── network_topology.csv         # Topo mạng mặc định tự nạp khi khởi động
│   ├── 01_mesh_50_routers.csv       # Kịch bản kiểm thử lưới 50 router (Dijkstra vs BFS)
│   ├── 02..09_*.csv                 # Bộ 9 kịch bản kiểm thử biên & tải nặng
│   └── network_events.txt           # Nhật ký sự kiện được ghi nối tiếp khi chạy
├── docs/
│   ├── ClassDiagram.puml            # Đặc tả sơ đồ lớp UML (PlantUML)
│   └── testScenarioTutorial.md      # Hướng dẫn chi tiết kịch bản kiểm thử
├── include/
│   ├── core/                        # Interface.hpp, Packet.hpp, Route.hpp, Router.hpp, RoutingTable.hpp
│   ├── routing/                     # RoutingStrategy.hpp, StrategyFactory.hpp, Static/BFS/Dijkstra
│   └── management/                  # Administrator.hpp, CsvTopologyStorage.hpp, Exceptions.hpp, TextLogger.hpp
└── src/
    ├── main.cpp                     # Giao diện menu CLI 10 chức năng
    ├── core/                        # Cài đặt các lớp tầng Core
    ├── routing/                     # Cài đặt các chiến lược định tuyến & Factory
    └── management/                  # Cài đặt Facade, lưu trữ CSV & ghi log
```

---

## Yêu cầu môi trường

- **CMake:** `>= 3.16`
- **Trình biên dịch C++20** (hỗ trợ đầy đủ `<format>` và `<chrono>`):
  - `GCC 13+` / `MinGW-w64 GCC 13+`
  - `Clang 17+`
  - `MSVC 2022` (Visual Studio 17.x)

---

## Hướng dẫn biên dịch và chạy

> **Lưu ý:** Luôn chạy chương trình từ **thư mục gốc dự án** để đường dẫn tương đối `./data/` khớp chính xác.

### 1. Biên dịch (chế độ Debug kiểm tra chặt `-Werror`)

```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

*(Để tối ưu hiệu năng khi chạy thực tế, thay `Debug` bằng `Release`.)*

### 2. Chạy chương trình chính

- **Linux / macOS:**
  ```bash
  ./build/RoutingSimulation
  ```
- **Windows (PowerShell / CMD):**
  ```powershell
  .\build\RoutingSimulation.exe
  ```

### 3. Chạy bộ kiểm thử tự động (tùy chọn)

`CMakeLists.txt` sẽ tự động tạo thêm mục tiêu `test_app` nếu bạn đặt tệp kiểm thử tại `tests/test_main.cpp`:

```bash
cmake --build build --target test_app
./build/test_app        # Linux / macOS
.\build\test_app.exe    # Windows
```

---

## Hướng dẫn sử dụng (Menu CLI)

Sau khi khởi động, chương trình tự động nạp `./data/network_topology.csv` và hiển thị menu:

| Phím | Chức năng |
| :---: | :--- |
| `1` | In toàn bộ bảng định tuyến (Static & Dynamic) của các Router |
| `2` | Mô phỏng gửi gói tin (nhập IP nguồn, IP đích, nội dung, TTL) |
| `3` | Bật/tắt trạng thái cổng giao tiếp (`UP`/`DOWN`) đồng bộ hai đầu kết nối |
| `4` | Thêm tuyến định tuyến tĩnh (Static Route) cho một Router |
| `5` | Xóa tuyến định tuyến tĩnh theo IP đích |
| `6` | Nạp cấu hình topo mạng từ tệp CSV trong `./data/` |
| `7` | Xuất cấu hình topo mạng hiện tại ra tệp CSV trong `./data/` |
| `8` | Hội tụ lại toàn mạng (cập nhật lại bảng động toàn hệ thống) |
| `9` | Chuyển đổi chiến lược định tuyến (`bfs` / `dijkstra` / `static`) |
| `0` | Thoát chương trình |

---

## Định dạng tệp cấu hình CSV

Tệp cấu hình bỏ qua dòng trống, dòng chú thích bắt đầu bằng `#` và hỗ trợ cả xuống dòng Windows (`CRLF`). Ba loại bản ghi được hỗ trợ:

```csv
ROUTER,<ip>
LINK,<ipA>,<ifaceA>,<ipB>,<ifaceB>,<cost>,<UP|DOWN>
STATIC,<routerIP>,<destIP>,<nextIP>,<ifaceId>,<hopCount>,<cost>
```

---

## Phân công nhóm (Nhóm 11)

| Thành viên | Mã học viên | Vai trò & Module phụ trách |
| :--- | :---: | :--- |
| **Lê Nguyễn Hiếu An** *(Nhóm trưởng)* | `202501240` | Module `management` (`Administrator`, `CsvTopologyStorage`, `TextLogger`, `Exceptions`), `main.cpp`, `CMakeLists.txt`, UML, tích hợp & kiểm thử |
| **Nguyễn Doãn Duy Hưng** | `202501109` | Module `core` (`Router`, `Interface`, `Route`, `RoutingTable`, `Packet`), UML & báo cáo |
| **Ninh Anh Vũ** | `202501241` | Module `routing` (`RoutingStrategy`, `StrategyFactory`, `StaticRouting`, `ShortestPathRouting`, `CostBasedRouting`), UML & báo cáo |
