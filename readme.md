# EmbeddedDinoShooter - Game Bắn Trứng Khủng Long Nhúng trên STM32F429I-DISCO

Dự án này là trò chơi bắn bóng/bắn trứng phong cách Bubble Shooter được phát triển trên Kit vi điều khiển **STM32F429I-DISCO** sử dụng framework giao diện đồ họa **TouchGFX** và công cụ **STM32CubeIDE**. Trò chơi kết hợp giữa đồ họa tương tác mượt mà và tương tác phần cứng thực tế (Joystick, Nút nhấn, Động cơ rung phản hồi haptic).

---

## 1. Cấu hình Phần cứng & Ngoại vi (Hardware Specs & Peripherals)

*   **Vi điều khiển**: STM32F429ZI (lõi ARM Cortex-M4, chạy ở xung nhịp 180 MHz).
*   **Màn hình hiển thị**: TFT LCD 2.4" tích hợp trên board, độ phân giải **240x320** pixel, độ sâu màu **16bpp (RGB565)**.
*   **Thiết bị điều khiển**:
    *   **Joystick 2 trục**: Sử dụng trục X để xoay súng ngắm (góc bắn từ $30^\circ$ đến $150^\circ$). Tín hiệu tương tự được đọc qua bộ ADC của MCU:
        *   Trục X: Kết nối với **ADC1 - Kênh 13** (đầu đọc joystick).
        *   Trục Y: Kết nối với **ADC2 - Kênh 5**.
    *   **Nút nhấn bắn (Fire Button)**: Sử dụng **User Button** tích hợp trên board (chân **PA0**, cấu hình chế độ Input, tích cực mức cao `HIGH`).
*   **Phản hồi xúc giác (Haptic Feedback)**:
    *   **Động cơ rung**: Kết nối với chân GPIO **PD5** (cấu hình Output Push-Pull).
    *   Động cơ sẽ rung trong **1.5 giây** (90 ticks) khi mới khởi động vào trò chơi để kiểm tra phần cứng và kết nối.
    *   Khi người chơi kích nổ nhóm bóng thành công, động cơ rung phản hồi trong **0.5 giây** (30 ticks).
*   **Chân kiểm tra hiệu năng (Performance Test GPIOs)**:
    *   `PE2` (VSYNC_FREQ)
    *   `PE3` (RENDER_TIME)
    *   `PE4` (FRAME_RATE)
    *   `PE5` (MCU_ACTIVE)

---

## 2. Các Màn hình & Luồng Giao diện (TouchGFX UI Screens)

Hệ thống giao diện được thiết kế theo mô hình **MVP (Model-View-Presenter)** của TouchGFX gồm 4 màn hình chính:

1.  **IntroScreen**: Màn hình chào mừng khi khởi động thiết bị, chứa logo giới thiệu dự án.
2.  **GSMenu**: Menu chính của trò chơi:
    *   Chứa nút dẫn tới màn hình chơi (`GSPlay`) hoặc màn hình chọn màn (`Stage`).
    *   Nút hiển thị điểm số cao nhất (**High Score**) dưới dạng cửa sổ Popup bán trong suốt (Semi-transparent overlay).
3.  **Stage (Difficulty Selection)**: Lựa chọn độ khó cho trò chơi:
    *   **Stage 1 (Dễ)**: Lưới trứng xuất phát với 3 hàng đầu. Chu kỳ tự động hạ lưới và sinh hàng trứng mới là **30 giây** (1800 ticks).
    *   **Stage 2 (Trung bình)**: Lưới trứng xuất phát với 4 hàng đầu. Chu kỳ tự động hạ lưới và sinh hàng trứng mới là **20 giây** (1200 ticks).
    *   **Stage 3 (Khó)**: Lưới trứng xuất phát với 5 hàng đầu. Chu kỳ tự động hạ lưới và sinh hàng trứng mới là **12 giây** (720 ticks).
4.  **GSPlay (Gameplay Screen)**: Màn hình trực tiếp chơi game, hiển thị điểm số hiện tại, khẩu súng ngắm, trứng đang chờ bắn, quả trứng dự phòng tiếp theo và lưới trứng liên tục dịch chuyển.

---

## 3. Logic & Thuật toán Trò chơi (Game Logic & Algorithms)

*   **Hệ tọa độ & Lưới bóng**:
    *   Lưới bóng gồm `ROWS` x `COLS` phần tử.
    *   Để tạo giao diện dạng tổ ong (các quả trứng xếp xen kẽ), các hàng lẻ (hàng index 1, 3, 5...) được cấu hình lệch phải 16 pixel so với hàng chẵn.
    *   Hàng 0 luôn được giữ trống ban đầu làm vùng đệm giúp bóng bắn lên dễ dàng dính vào trần.
*   **Cơ chế bắn bóng & Đường ngắm (Aiming & Firing)**:
    *   Góc bắn của súng được tính toán dựa trên giá trị trục X đọc từ Joystick (chuẩn hóa về dải góc $30^\circ - 150^\circ$).
    *   Đường ngắm dự đoán trước hướng bắn bao gồm chuỗi **8 chấm tròn nhỏ (aim dots)** vẽ động theo hàm lượng giác $\cos$ và $\sin$ của góc bắn hiện tại.
    *   Viên đạn bay với vận tốc không đổi `BULLET_SPEED = 6.0` pixel/tick.
    *   Khi đạn va chạm với biên trái hoặc biên phải của màn hình, vận tốc trục X đổi dấu (`bulletVX = -bulletVX`) giúp đạn nảy lại.
*   **Cơ chế va chạm & Gắn lưới (Collision & Snapping)**:
    *   Hệ thống liên tục kiểm tra khoảng cách Euclide giữa tâm viên đạn đang bay và tất cả các quả trứng đang có trong lưới.
    *   Bán kính va chạm được giới hạn bằng $90\%$ chiều cao ô lưới (`CELL_H * 0.9`).
    *   Khi phát hiện va chạm:
        *   Nếu chạm bóng trong lưới: Viên đạn sẽ tìm trong các ô trống xung quanh ô bị chạm quả bóng nào gần tâm viên đạn nhất và gắn vào đó.
        *   Nếu chạm trần (vượt qua hàng 0): Viên đạn tự động được gắn vào hàng 0 tại cột tương ứng với tọa độ X hiện tại của đạn.
*   **Thuật toán nổ bóng (Match-3 & DFS/BFS)**:
    *   Sau khi đạn dính vào ô lưới, hệ thống sử dụng thuật toán **DFS (Depth-First Search)** để tìm tất cả các bóng cùng màu nối liền với bóng vừa bắn.
    *   Để đảm bảo an toàn cho vùng nhớ Stack của vi điều khiển (vốn rất nhỏ trên MCU), thuật toán DFS được thiết kế tối ưu bằng cách **sử dụng cấu trúc Stack thủ công dạng mảng tĩnh** thay vì đệ quy.
    *   Nếu nhóm bóng cùng màu tìm được có số lượng $\ge 3$:
        *   Kích nổ (xóa khỏi lưới, chuyển ô lưới về trạng thái `EMPTY_CELL`).
        *   Cộng điểm: Mỗi quả bóng nổ cộng **10 điểm**.
        *   Cập nhật trạng thái màu bóng hiện hữu trong lưới (để tránh nạp bóng có màu đã biến mất hoàn toàn trên lưới vào súng).
        *   Bật chân xuất tín hiệu **PD5** để kích hoạt động cơ rung trong 0.5 giây tạo phản hồi vật lý.
*   **Điều kiện kết thúc game (Game Over)**:
    *   Sau mỗi chu kỳ thời gian (tùy theo Stage đã chọn) hoặc sau khi thêm hàng trứng mới từ phía trên, nếu có bất kỳ quả trứng nào chạm đến hàng cuối cùng của lưới (`ROWS - 1`), trò chơi kết thúc. Hệ thống tự động chuyển về màn hình Menu chính (`GSMenu`).
*   **Lưu trữ điểm cao**:
    *   Điểm số được đồng bộ hóa liên tục qua lớp `Model` dùng chung. Nếu điểm hiện tại vượt qua kỷ lục trước đó, nó sẽ ghi đè và lưu lại làm điểm cao nhất (High Score).

---

## 4. Cấu trúc Thư mục Dự án (Project Folder Structure)

*   `Core/Src/main.c`: Khởi tạo phần cứng hệ thống (Clock, ADC, GPIO, SDRAM, LTDC màn hình...). Chứa mã nguồn đọc ngoại vi thực tế:
    *   [main.c](file:///c:/Users/ADMIN/Desktop/henhungnew/EggShooter_HUST_2026_2/EmbeddedDinoShooter/Core/Src/main.c#L1058-L1094): Khai báo hàm `Joystick_Read` (đọc ADC1/ADC2) và `Button_IsPressed` (đọc GPIO nút User).
*   `TouchGFX/`: Thư mục dự án thiết kế UI của TouchGFX.
    *   `TouchGFX/EmbeddedDinoShooter.touchgfx`: File cấu hình dự án trên TouchGFX Designer.
    *   `TouchGFX/gui/`: Chứa mã nguồn viết bằng C++ điều khiển giao diện game:
        *   `include/gui/model/Model.hpp` & `src/model/Model.cpp`: Lưu trữ và đồng bộ hóa High Score và Selected Stage giữa các presenter.
        *   `src/gsplay_screen/GSPlayView.cpp`: File quan trọng nhất chứa toàn bộ vòng lặp trò chơi (`handleTickEvent`), logic bắn bóng, tính toán va chạm vật lý, thuật toán loang DFS tìm nhóm bóng cùng màu, điều khiển bật/tắt GPIO chân PD5 rung động cơ phản hồi.
        *   `src/gsmenu_screen/GSMenuView.cpp`: Quản lý hiển thị menu chính và popup High Score.
        *   `src/stage_screen/StageView.cpp`: Nhận sự kiện chọn độ khó để lưu cấu hình vào `Model`.

---

## 5. Hướng dẫn Biên dịch và Nạp chương trình (Build & Flash)

1.  **Mô phỏng trên Máy tính (PC Simulator)**:
    *   Mở file `TouchGFX/EmbeddedDinoShooter.touchgfx` bằng công cụ **TouchGFX Designer**.
    *   Bấm **Run Simulator** để chơi thử trên PC. Khi chạy Simulator, bạn có thể click và kéo chuột trên màn hình để xoay súng ngắm và click chuột để bắn (tương đương với Joystick và Button ngoài đời thực).
2.  **Biên dịch và Nạp lên Kit thật**:
    *   Mở thư mục dự án bằng **STM32CubeIDE**.
    *   Kết nối Kit **STM32F429I-DISCO** vào máy tính qua cổng USB ST-LINK.
    *   Build dự án (chọn cấu hình Debug hoặc Release).
    *   Chọn **Run** hoặc **Debug** để nạp trực tiếp chương trình xuống bo mạch.
    *   Kết nối Joystick và Động cơ rung vào các chân tương ứng trên bo mạch (ADC1 Ch13, ADC2 Ch5, GPIO PD5, GPIO PA0 cho nút nhấn nếu không dùng User Button mặc định) để trải nghiệm trò chơi đầy đủ.