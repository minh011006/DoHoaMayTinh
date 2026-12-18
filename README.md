# Mô phỏng cánh tay robot 3D gắp và thả vật thể

Ứng dụng C++17 dùng OpenGL và FreeGLUT để mô phỏng một cánh tay có đế xoay, vai, khuỷu, cổ tay và kẹp hai ngón. Vật nằm trên bàn lúc khởi động. Chu trình tự động gắp vật, chuyển đến khay, thả và rút tay về.

## Build Release trên Windows

Dùng Visual Studio Build Tools 2019 x64 và bản FreeGLUT x64 có `FreeGLUTConfig.cmake`. Mở PowerShell trong repo và đặt `$freeglut` trỏ vào thư mục cài đặt FreeGLUT. Ví dụ sử dụng SDK đã build trên máy thi thử.

```powershell
$cmake = 'C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$ctest = Join-Path (Split-Path $cmake) 'ctest.exe'
$freeglut = (Resolve-Path '..\DoHoaMayTinh-bezier-review\build\freeglut-sdk').Path
& $cmake -S . -B build -G 'Visual Studio 16 2019' -A x64 "-DCMAKE_PREFIX_PATH=$freeglut"
& $cmake --build build --config Release
& $ctest --test-dir build -C Release --output-on-failure
```

CMake chép `freeglut.dll` cạnh `build\Release\robot_arm_demo.exe`. Mở bản demo từ thư mục repo.

```powershell
.\run_robot.cmd
```

## Điều khiển

| Phím hoặc thao tác | Tác dụng |
|---|---|
| **A / D** | Xoay đế quanh trục Y |
| **W / S** | Nâng hoặc hạ vai |
| **Q / E** | Gập hoặc duỗi khuỷu |
| **Z / X** | Xoay cổ tay |
| **C** | Đóng kẹp / gắp |
| **V** | Mở kẹp / thả |
| **Kéo chuột trái** | Xoay góc nhìn |
| **Space** | Chạy tự động một lượt từ vị trí gắp |
| **R** | Đưa tay robot và vật về vị trí ban đầu |
| **Esc** | Thoát |

Nhấn **Space**, nhìn trạng thái ở đầu cửa sổ và quan sát vật đi cùng kẹp. Khi robot trở về, vật nằm lại trong khay. Nhấn **R** rồi **Space** để chạy lần nữa. Trong chu trình tự động, phím điều khiển khớp tạm dừng để các tư thế đi theo thứ tự.

Để gắp thủ công, nhấn **V** mở kẹp rồi điều khiển các khớp cho vật nằm giữa hai ngón và hai đệm chạm được vào vật. Nhấn **C** để đóng. Khi trạng thái hiện **Đang giữ vật**, các phím khớp sẽ di chuyển cả vật. Nếu hiện **Chưa gắp được**, nhấn **V** để mở và căn lại. Nhấn **V** khi đang giữ để vật rơi xuống mặt bàn hoặc khay ngay bên dưới.

Có thể thử một lượt bằng các lần bấm ngắn sau.

1. Nhấn **R**, rồi **D** 8 lần, **E** 4 lần, **X** 1 lần và **S** 5 lần. Các góc lần lượt là đế 32°, vai 40°, khuỷu −80°, cổ tay −50°.
2. Nhấn **C**, kiểm tra **Đang giữ vật**, rồi nhấn **W** một lần để thấy vật rời bàn cùng kẹp.
3. Nhấn thêm **W** 2 lần, **Z** 3 lần, **A** 15 lần, **S** 2 lần và **X** 2 lần để đưa vật đến khay. Nhấn **V** để thả.

## Biến đổi phân cấp

Mỗi khớp có một hệ tọa độ. Hệ vai lấy hướng từ đế rồi quay thêm góc vai. Hệ khuỷu nằm ở cuối cánh tay trên và lấy hướng từ vai. Hệ kẹp làm tương tự ở cuối cẳng tay. Chương trình dùng chính các hệ tọa độ này để vẽ và tính tâm kẹp. Khi gắp, chương trình lưu vị trí và hướng của vật tương đối với kẹp rồi đổi chúng về tọa độ thế giới mỗi khung hình. Khi mở kẹp, vật giữ tư thế tại thời điểm nhả và nằm lại trên khay. Các tư thế tự động được nội suy theo thời gian để vận tốc giảm dần khi tới mỗi điểm dừng.
