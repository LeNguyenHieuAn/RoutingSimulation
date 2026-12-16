#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

#ifdef _WIN32
#include <windows.h>
#endif

#include "Administrator.hpp"
#include "CsvTopologyStorage.hpp"
#include "TextLogger.hpp"

static const std::string LOG_FILE = "./data/network_events.txt";

static std::string readAll(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return "";
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static size_t logSize(const std::string& path) {
    return readAll(path).size();
}

static std::string readSince(const std::string& path, size_t offset) {
    const std::string content = readAll(path);
    if (offset >= content.size()) return "";
    return content.substr(offset);
}

static void printHeader(int index, const std::string& title,
                        const std::string& scenario,
                        const std::string& expected) {
    std::cout << "\n----------------------------------------------------------------------\n";
    std::cout << "[Kịch bản " << (index < 10 ? "0" : "") << index << "/10] " << title << "\n";
    std::cout << "  Tình huống : " << scenario << "\n";
    std::cout << "  Kỳ vọng    : " << expected << "\n";
}

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    int pass = 0;
    int fail = 0;
    int idx = 0;

    std::cout << "======================================================================\n";
    std::cout << "    KIỂM THỬ TỰ ĐỘNG HỆ THỐNG MÔ PHỎNG ROUTER & ĐỊNH TUYẾN (OOP)\n";
    std::cout << "    Log được ghi nối tiếp (không xóa) tại: " << LOG_FILE << "\n";
    std::cout << "======================================================================\n";

    auto runCase = [&](const std::string& title,
                       const std::string& scenario,
                       const std::string& expected,
                       auto testFn) {
        ++idx;
        printHeader(idx, title, scenario, expected);
        try {
            std::string actual = testFn();
            std::cout << "  Thực tế    : " << actual << "\n";
            std::cout << "  Kết quả    : [ ĐẠT ]\n";
            ++pass;
        } catch (const std::exception& e) {
            std::cout << "  Thực tế    : LỖI -> " << e.what() << "\n";
            std::cout << "  Kết quả    : [ KHÔNG ĐẠT ]\n";
            ++fail;
        }
    };

    runCase(
        "So sánh thuật toán Dijkstra (chi phí) và BFS (số chặng) trên mạng 50 router",
        "Gửi gói tin từ 10.0.0.0 đến 10.0.4.9 (TTL=64), sau đó đổi chiến lược trực tiếp.",
        "Dijkstra chọn đường rẻ nhất (13 chặng, TTL còn 51); BFS chọn đường ít chặng nhất (1 chặng, TTL còn 63).",
        [&]() -> std::string {
            Administrator admin(LOG_FILE);
            admin.importNetworkFromCsv("./data/01_mesh_50_routers.csv");

            size_t pos = logSize(LOG_FILE);
            admin.sendPacket("10.0.0.0", "10.0.4.9", "dijkstra_test", 64);
            if (readSince(LOG_FILE, pos).find("remaining TTL=51") == std::string::npos)
                throw std::runtime_error("Dijkstra không đạt TTL=51");

            admin.changeGlobalStrategy("bfs");
            pos = logSize(LOG_FILE);
            admin.sendPacket("10.0.0.0", "10.0.4.9", "bfs_test", 64);
            if (readSince(LOG_FILE, pos).find("remaining TTL=63") == std::string::npos)
                throw std::runtime_error("BFS không đạt TTL=63");

            return "Dijkstra giao thành công sau 13 chặng (TTL=51); đổi sang BFS đi tắt 1 chặng (TTL=63).";
        });

    runCase(
        "Chống treo chương trình khi gặp vòng lặp định tuyến tĩnh (Routing Loop)",
        "Nạp mạng có vòng lặp R1 -> R2 -> R3 -> R1 và gửi gói tin TTL=7 đến R4.",
        "Gói tin tự giảm TTL về 0 và bị hủy an toàn, chương trình không bị treo.",
        [&]() -> std::string {
            Administrator admin(LOG_FILE);
            admin.importNetworkFromCsv("./data/02_static_routing_loop.csv");
            admin.changeGlobalStrategy("static");

            const size_t pos = logSize(LOG_FILE);
            admin.sendPacket("R1", "R4", "loop_test", 7);
            if (readSince(LOG_FILE, pos).find("expired TTL") == std::string::npos)
                throw std::runtime_error("Không ghi nhận hủy gói tin do hết TTL");

            return "Gói tin dừng đúng lúc khi hết TTL (ghi log 'expired TTL'), hệ thống an toàn.";
        });

    runCase(
        "Tự động chuyển đường khi đứt cáp liên tiếp (Auto-Reroute & Recovery)",
        "Cắt lần lượt 3 đường truyền pA, pB, pC (mất mạng hoàn toàn), sau đó bật lại pA.",
        "Tự chuyển sang đường dự phòng (TTL 19 -> 18 -> 17); mất hết thì báo lỗi; bật lại pA thì khôi phục TTL=19.",
        [&]() -> std::string {
            Administrator admin(LOG_FILE);
            admin.importNetworkFromCsv("./data/03_cascading_failover.csv");

            size_t pos = logSize(LOG_FILE);
            admin.sendPacket("SRC", "DST", "p1", 20);
            if (readSince(LOG_FILE, pos).find("remaining TTL=19") == std::string::npos)
                throw std::runtime_error("Đường chính không đạt TTL=19");

            admin.setLinkStatus("SRC", "pA", false);
            pos = logSize(LOG_FILE);
            admin.sendPacket("SRC", "DST", "p2", 20);
            if (readSince(LOG_FILE, pos).find("remaining TTL=18") == std::string::npos)
                throw std::runtime_error("Đường phụ 1 không đạt TTL=18");

            admin.setLinkStatus("SRC", "pB", false);
            pos = logSize(LOG_FILE);
            admin.sendPacket("SRC", "DST", "p3", 20);
            if (readSince(LOG_FILE, pos).find("remaining TTL=17") == std::string::npos)
                throw std::runtime_error("Đường phụ 2 không đạt TTL=17");

            admin.setLinkStatus("SRC", "pC", false);
            pos = logSize(LOG_FILE);
            admin.sendPacket("SRC", "DST", "p4", 20);
            if (readSince(LOG_FILE, pos).find("Packet delivered") != std::string::npos)
                throw std::runtime_error("Mất hết đường nhưng gói tin vẫn giao thành công");

            admin.setLinkStatus("SRC", "pA", true);
            admin.convergeNetwork();
            pos = logSize(LOG_FILE);
            admin.sendPacket("SRC", "DST", "p5", 20);
            if (readSince(LOG_FILE, pos).find("remaining TTL=19") == std::string::npos)
                throw std::runtime_error("Không khôi phục được đường chính");

            return "Tự chuyển 3 nhánh (TTL 19->18->17), chặn đúng khi mất mạng, bật lại pA phục hồi TTL=19.";
        });

    runCase(
        "Xử lý chu trình chi phí bằng 0 (Zero-Cost Cycle)",
        "Nạp mạng có cạnh chi phí = 0 tạo thành vòng tròn và gửi gói tin Z1 -> Z3 (TTL=10).",
        "Dijkstra không lặp vô hạn, giao gói tin thành công với TTL=9.",
        [&]() -> std::string {
            Administrator admin(LOG_FILE);
            admin.importNetworkFromCsv("./data/04a_zero_cost_cycle.csv");

            const size_t pos = logSize(LOG_FILE);
            admin.sendPacket("Z1", "Z3", "zero_cost", 10);
            if (readSince(LOG_FILE, pos).find("remaining TTL=9") == std::string::npos)
                throw std::runtime_error("Không giao được gói tin Z1 -> Z3");

            return "Thuật toán thoát vòng an toàn, gói tin đến đích Z3 (TTL=9).";
        });

    runCase(
        "Phát hiện tràn số chi phí đường truyền (Integer Overflow)",
        "Nạp mạng có tổng chi phí vượt quá giới hạn số nguyên 64-bit (LLONG_MAX).",
        "Hệ thống chủ động ném ngoại lệ std::overflow_error thay vì tính sai chi phí âm.",
        [&]() -> std::string {
            Administrator admin(LOG_FILE);
            bool caught = false;
            try {
                admin.importNetworkFromCsv("./data/04b_overflow_cost.csv");
            } catch (const std::overflow_error&) {
                caught = true;
            }
            if (!caught) throw std::runtime_error("Không bắt được lỗi tràn số std::overflow_error");
            return "Đã chặn đúng lỗi tràn số và ném ngoại lệ std::overflow_error hợp lệ.";
        });

    runCase(
        "Chuyển cổng dự phòng trên nhiều kết nối song song (Parallel Links)",
        "Hai router R1-R2 nối qua 3 cổng song song; tắt cổng tốt nhất eth1 rồi gửi gói tin.",
        "Hệ thống tự chuyển sang cổng dự phòng eth2 và giao thành công (TTL=9).",
        [&]() -> std::string {
            Administrator admin(LOG_FILE);
            admin.importNetworkFromCsv("./data/05_parallel_multilinks.csv");
            admin.setLinkStatus("R1", "eth1", false);

            const size_t pos = logSize(LOG_FILE);
            admin.sendPacket("R1", "R2", "parallel", 10);
            if (readSince(LOG_FILE, pos).find("remaining TTL=9") == std::string::npos)
                throw std::runtime_error("Không chuyển được sang cổng dự phòng");

            return "Tự động chuyển từ eth1 sang cổng dự phòng eth2, giao gói tin R1->R2 (TTL=9).";
        });

    runCase(
        "Quy tắc ưu tiên tuyến tĩnh (Static Route) trước tuyến động (Dynamic Route)",
        "Tuyến tĩnh R1->R3 trỏ qua cổng đang tắt (DOWN); sau đó xóa tuyến tĩnh này và gửi lại.",
        "Còn tuyến tĩnh thì bị chặn đúng quy tắc; xóa xong tự chuyển qua tuyến động R1->R2->R3 (TTL=8).",
        [&]() -> std::string {
            Administrator admin(LOG_FILE);
            admin.importNetworkFromCsv("./data/06_poisoned_static_route.csv");

            size_t pos = logSize(LOG_FILE);
            admin.sendPacket("R1", "R3", "blocked", 10);
            if (readSince(LOG_FILE, pos).find("Packet delivered") != std::string::npos)
                throw std::runtime_error("Tuyến tĩnh đang DOWN nhưng gói tin vẫn đi qua");

            admin.removeStaticRoute("R1", "R3");
            pos = logSize(LOG_FILE);
            admin.sendPacket("R1", "R3", "fallback", 10);
            if (readSince(LOG_FILE, pos).find("remaining TTL=8") == std::string::npos)
                throw std::runtime_error("Không chuyển sang tuyến động sau khi xóa Static");

            return "Chặn đúng khi còn Static DOWN; sau khi xóa đã tự đi qua R1->R2->R3 (TTL=8).";
        });

    runCase(
        "Lọc dữ liệu bẩn trong tệp CSV đầu vào (Corrupted CSV)",
        "Nạp tệp CSV chứa dòng comment, ký tự Windows CRLF, chi phí âm và trạng thái sai 'MAYBE'.",
        "Bỏ qua tất cả dòng lỗi, chỉ nạp đúng 1 kết nối hợp lệ (eth0) mà không văng lỗi chương trình.",
        [&]() -> std::string {
            TextLogger logger(LOG_FILE);
            std::unordered_map<std::string, std::shared_ptr<Router>> routers;
            CsvTopologyStorage::loadTopology("./data/07_hostile_corrupted.csv", routers, logger);
            const size_t ifCount = routers["R1"]->getInterfaces().size();
            if (ifCount != 1) {
                throw std::runtime_error("Kỳ vọng 1 cổng hợp lệ trên R1, thực tế có " + std::to_string(ifCount));
            }
            return "Bỏ qua toàn bộ dòng sai định dạng/'MAYBE', nạp đúng 1 cổng hợp lệ trên R1.";
        });

    runCase(
        "Gửi gói tin tới chính mình (Loopback) và nút cô lập (Isolated Node)",
        "Gửi R1 -> R1 (TTL=42) và gửi R1 -> ISLAND (router bị cô lập hoàn toàn).",
        "R1 -> R1 giữ nguyên TTL=42; gửi tới ISLAND báo không có đường đi (No route to ISLAND).",
        [&]() -> std::string {
            Administrator admin(LOG_FILE);
            admin.importNetworkFromCsv("./data/08_self_and_isolated.csv");

            size_t pos = logSize(LOG_FILE);
            admin.sendPacket("R1", "R1", "self", 42);
            if (readSince(LOG_FILE, pos).find("remaining TTL=42") == std::string::npos)
                throw std::runtime_error("Gửi cho chính mình sai TTL");

            pos = logSize(LOG_FILE);
            admin.sendPacket("R1", "ISLAND", "isolated", 10);
            if (readSince(LOG_FILE, pos).find("No route to ISLAND") == std::string::npos)
                throw std::runtime_error("Không báo lỗi No route to ISLAND");

            return "R1->R1 nhận ngay với TTL=42; R1->ISLAND báo đúng 'No route to ISLAND'.";
        });

    runCase(
        "Nạp lại mạng mới xóa sạch dữ liệu mạng cũ (Reload Lifecycle)",
        "Nạp tệp 08 (có router ISLAND), sau đó nạp đè tệp 09 (chỉ có A, B, C) rồi thử gửi tới ISLAND.",
        "Router 'ISLAND' của mạng cũ bị xóa sạch, gửi tới ISLAND bị từ chối bằng ngoại lệ.",
        [&]() -> std::string {
            Administrator admin(LOG_FILE);
            admin.importNetworkFromCsv("./data/08_self_and_isolated.csv");
            admin.importNetworkFromCsv("./data/09_reload_lifecycle.csv");
            bool oldStillExists = false;
            try {
                admin.sendPacket("A", "ISLAND", "ghost", 10);
                oldStillExists = true;
            } catch (const std::invalid_argument&) {
                oldStillExists = false;
            }
            if (oldStillExists)
                throw std::runtime_error("Router cũ 'ISLAND' vẫn còn tồn tại trong mạng mới");
            return "Đã xóa sạch dữ liệu mạng cũ; router 'ISLAND' không còn tồn tại trong mạng mới.";
        });

    std::cout << "\n======================================================================\n";
    std::cout << "  TỔNG KẾT KIỂM THỬ: " << pass << "/" << (pass + fail)
              << " KỊCH BẢN ĐẠT (" << (pass * 100 / (pass + fail)) << "%)\n";
    std::cout << "  TRẠNG THÁI       : "
              << (fail == 0 ? "HỆ THỐNG HOẠT ĐỘNG CHÍNH XÁC" : "CÓ KỊCH BẢN CHƯA ĐẠT") << "\n";
    std::cout << "  TỆP LOG ĐÃ LƯU   : " << LOG_FILE << "\n";
    std::cout << "======================================================================\n";

    return fail == 0 ? 0 : 1;
}