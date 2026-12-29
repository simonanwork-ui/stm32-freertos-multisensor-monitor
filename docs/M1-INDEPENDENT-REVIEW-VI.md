# Rà soát M1 và kế hoạch nghiệm thu V1

Đối tượng duy nhất là [e80e4e22ad1403947be894f0f963c73594706585](https://github.com/simonanwork-ui/stm32-freertos-multisensor-monitor/tree/e80e4e22ad1403947be894f0f963c73594706585). Chưa đủ điều kiện phát hành. P0 chặn nghiệm thu, P1 cần xử lý trước thử tích hợp dài, P2 phục vụ bảo trì và bàn giao. Các ngưỡng thử dưới đây là đề xuất, chưa phải kết quả.

## Bằng chứng đã kiểm tra trên cloud

- [REVIEW.md](REVIEW.md) dòng 15–22 là lịch sử. Dòng 16 đã cũ. Core/Src/main.c:527–534 đặt delay 20 ms bên ngoài vTaskSuspendAll. HAL_GetTick đo phần DHT11_Handle trong vùng treo lập lịch, không bao trọn suspend/resume hay chứng minh ngắt bị khóa.
- Đối chiếu [M1-DHT11-VALIDATION.md](M1-DHT11-VALIDATION.md) dòng 15–34 với [baseline](m1-evidence/M1-baseline-20261229-samples.txt) dòng 1–20, [Timing32](m1-evidence/M1-Timing32-20261230-samples.csv) và [idle](m1-evidence/M1-idle-20261230-samples.csv) dòng 2–101. Trung bình baseline 24,40 ms, trung gian 92/100 thành công (4,00 ms trên mẫu tốt), cuối 100/100 (3,99 ms), giảm khoảng 83,6% so với baseline. Độ phân giải ms giới hạn kết luận.
- [UART cuối](m1-evidence/M1-idle-20261230-uart.log) có 102 DATA với cùng chín khóa, Δtick 1010–1022 ms. DHT hợp lệ 101/102 do có khung khởi động trước lần đọc đầu. MPU hợp lệ **0/102**. Số lần phát DATA và số giao dịch độc lập.
- Đã so nội dung gateway.c, gateway.h, protocol.c, queue.c, output.c với nhánh [gateway-v1](https://github.com/simonanwork-ui/linux-stm32-sensor-gateway/tree/gateway-v1), biên dịch GCC C11 -O2 -Wall -Wextra -Werror -pthread -D_DEFAULT_SOURCE trong thư mục tạm. Phát lại toàn log qua `./gateway - capture.csv 19273` với khoảng nghỉ 12 ms sau mỗi DATA. valid=102 ignored=503 malformed=0 dropped=0, CSV 102 dòng dữ liệu đúng thứ tự và giá trị tick. Đây là replay tăng tốc bổ sung cho PTY và replay 15 khung đã báo trước đó. Chưa thử UART Linux trực tiếp, thời gian thực hay soak.
- Chỉ đọc tĩnh firmware theo SHA qua GitHub. Cloud không có armcc, armclang hay arm-none-eabi-gcc. Không build lại firmware, không flash hoặc đo board. Keil 0 lỗi/cảnh báo và SWD verify là thông tin lưu ở tài liệu M1 dòng 26.

## Phát hiện và tiêu chí đóng

Trong bảng, main.c thuộc Core/Src, RTOS là Middlewares/Third_Party/FreeRTOS/Source, cmsis_os.c thuộc RTOS/CMSIS_RTOS. Các đường dẫn khác tính từ gốc repo.

| Mức | Vị trí và tác động | Hướng xử lý và phép thử đề xuất |
|---|---|---|
| P0 | main.c:216–217,546–550,915–932,983–984 và log UART:20,229,528,558,585–588. DHT giảm 8 → 4 → 0 word, ba lần cuối vẫn Alive OK. Không còn biên đo được, có nguy cơ hỏng bộ nhớ. Chưa chứng minh đã tràn. | Thực hiện kiểm chứng P0 bên dưới trước mọi thay đổi kích thước. |
| P1 | main.c:186–247. Thiếu kiểm tra handle mutex, semaphore và lần lấy token ban đầu, mail, sáu task, event group, đường scheduler trả về. Có thể chạy thiếu thành phần. | Kiểm từng kết quả trước khi dùng, dừng an toàn với mã lỗi độc lập UART. Ép lỗi từng điểm tạo, 100% trường hợp không chạy hệ thống thiếu task hoặc dùng NULL. |
| P1 | main.c:132–139,554–580,625–658,698–714,757–830,1015–1028. Telemetry đọc nhiều volatile, alarm giữ mẫu cũ khi nguồn lỗi. Có thể ghép sai giá trị, cờ, warn và reason. | Một task tổng hợp nhận cả lỗi, lưu seq và tick từng nguồn, đánh giá rồi công bố một bản sao dưới mutex ngắn. Thử 10.000 lần đọc xen kẽ, 0 bản sai phiên bản. Mất mẫu quá 2,5 s DHT hoặc 200 ms MPU thì hạ cờ, loại khỏi quyết định mới, không tự xóa cảnh báo đang giữ chỉ vì mất nguồn. Thử cả tick wrap và mất từng nguồn 10 lần. |
| P1 | main.c:207,561–573,636–648,714 và cmsis_os.c:1214–1226,1257–1280. Alloc bỏ qua millisec, có báo lỗi nhưng put không kiểm. Lỗi put có thể giữ mất block, chưa thấy bằng chứng rò thực. | Đếm alloc/put/free lỗi riêng, trả block đúng một lần khi put thất bại, chỉ chuyển quyền khi thành công. Giữ consumer, vét 14 block, ép put lỗi 100 lần, sau xả lấy lại đủ 14 và số lỗi đúng. |
| P1 | main.c:717–753,804–827,861–871 và UART/UART.c:13–28. Hai nơi đặt ACTIVE, consumer xóa lỗi nguồn, log trước release có thể chờ mutex vô hạn. | Evaluator sở hữu ACTIVE, sensor sở hữu trạng thái, tách bộ đếm lỗi khỏi bit mức. Release trước log, tách cả log trong đường nhận mẫu, đếm release lỗi và quy định gộp xung khi bận. Thử 100 cạnh khi actuator rảnh dưới tải UART, từ mẫu vượt ngưỡng tới GPIO p99 ≤50 ms, max ≤100 ms. Kiểm 40/38 °C và ±35/±30°, 10 xung 100/100 ms, không bật lại bit sau clear. |
| P1 | main.c:550,603,696,860–871,915–962,983–988. Trộn tick và counter, Monitor tự OK, thiếu Telemetry. Alive chỉ chứng tỏ tiến triển giữa hai lần kiểm. | Theo dõi last_progress riêng last_valid, có trạng thái chưa chạy và deadline tính cả chuỗi xung 2 s. Giám sát Monitor bằng nguồn độc lập. Làm đứng từng task, phát hiện cả 6 trong ≤10 s, MPU lỗi nhưng còn retry phải hiện alive và invalid. |
| P1 | MPU6050/MPU6050.c:3,10–53,60–95,99–105 và main.c:603–666,744–747. Lỗi chung có thể từ init, WHO_AM_I, ghi cấu hình hoặc đọc. dt cố định 20 ms làm sai tích phân khi trễ. | Thực hiện M3 bên dưới. Không kết luận hỏng cảm biến, sai dây hay đã sửa MPU chỉ từ log. |
| P1 | main.c:442–445,1015–1028 và UART/UART.c:9–28. Delay tương đối gây trôi, bỏ dòng quá dài, không kiểm HAL TX. | Dùng lịch tuyệt đối, đếm timeout, quá dài và mất khung. Ép từng lỗi 10 lần, đối chiếu đủ 10. Kiểm nhịp và toàn vẹn ở M5. |
| P2 | main.c:216–235,686–830,1015–1028. TaskUART thực chất tổng hợp và xét alarm. | Đổi tên SensorEvaluator ở M4. Giữ hai task lấy mẫu vì chu kỳ khác nhau, actuator để phát xung độc lập, Telemetry cho nhịp 1 Hz, Monitor cho chẩn đoán. Chỉ thêm task TX nếu đo thấy nghẽn và còn RAM. |

## P0 trước M2

- cmsis_os.c:209–226 truyền trực tiếp stacksize. RTOS/portable/RVDS/ARM_CM3/portmacro.h:52–55 định nghĩa word 32 bit. RTOS/tasks.c:3809,3859–3877 đếm vùng mẫu tô còn nguyên theo word. 128 word = 512 B, 8/4/0 tương ứng 32/16/0 B tối thiểu quan sát được, không phải SP tức thời. UART/UART.c:9–20 dùng buffer cục bộ 256 B và vsnprintf trên stack bên gọi. Đây là nghi vấn cần đo A/B khi bật và tắt log DHT.
- MDK-ARM/Project.uvprojx:21,1274–1276 và Core/Inc/FreeRTOSConfig.h:58–68. RAM C8 20.480 B, RW + ZI báo cáo 272 + 18.200 = 18.472 B, chênh danh nghĩa 2.008 B. Kiểm map, MSP, vùng dự phòng và heap_4 15.360 B đã nằm trong ảnh RAM trước khi lập ngân sách. 9.408 B heap trống tại thời điểm đo không mở rộng stack đã cấp và không cộng thêm vào chênh lệch trên.
- RTOS/include/FreeRTOS.h:398,738 mặc định hai kiểm tra bằng 0 khi không override. Kiểm macro sau tiền xử lý, bật configCHECK_FOR_STACK_OVERFLOW=2 và configUSE_MALLOC_FAILED_HOOK=1 trên bản chẩn đoán, triển khai hook lưu mã/task tối giản, không printf hay cấp phát. Đối chiếu handle, PSP, guard, map và call graph khi format, lỗi và alarm. Chỉ điều chỉnh sau khi có số đo.
- Đề xuất thử 30 phút mỗi cấu hình an toàn, dừng ngay khi guard lỗi. Sau tối ưu yêu cầu mọi task ứng dụng còn ≥ max(32 word, 20% stack), không hook/reset, minimum-ever heap ≥1 KiB, heap không giảm dần sau warm-up. Xác nhận lại với build phát hành và MPU hoạt động.

## Thứ tự bàn giao đề xuất

1. **00** giữ trạng thái M1 đạt riêng phép đo DHT, chặn nghiệm thu tại P0. **04** cung cấp map, bảng stack/heap và kết quả thử P0. **05** giữ mẫu replay làm kiểm thử hồi quy.
2. **04 M2** đóng nhóm đồng bộ. Queue chuyển mẫu có thứ tự và quyền sở hữu, mutex bảo vệ bản sao hoặc đường TX riêng, event group biểu diễn trạng thái, semaphore nhị phân đánh thức actuator khi có cạnh. Không giữ khóa dữ liệu khi I/O. Giữ so sánh osOK theo cmsis_os.c:779–815.
3. **04 M3** đo từng lệnh và toàn vòng bằng timer, ghi HAL status/error, BUSY, WHO_AM_I kỳ vọng 0x68, ACK, địa chỉ theo AD0, nguồn và pull-up. BUSY ngoài 2 ms, timeout truyền 5 ms mỗi lệnh, init có tới 5 lệnh, đọc G/A hai lệnh. Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_hal_i2c.c:338,2571,2696 còn kiểm BUSY 25 ms nội bộ. Không suy ra trần 7 ms. Đo p95/max bình thường và khi NACK/BUSY, điều tra lệnh >30 ms. Kiểm retry khoảng 1 s và deinit/init, 10/10 lần phục hồi ≤3 s sau nối lại. Dùng dt giữa mẫu tốt, khởi tạo lại góc sau gián đoạn. Thử 1.000 cặp G/A ≥99% tốt, p95 khoảng mẫu ≤30 ms khi ổn định, sai số tĩnh ≤5° ở 0 và ±45° từng trục sau hiệu chuẩn.
4. **04 M4** tách driver, acquisition, evaluator, actuator, telemetry và diagnostics khỏi mã khởi tạo Cube. Sau mỗi bước chạy lại P0 và bộ kiểm thử M2/M3, **05** so schema trước/sau.
5. **04 + 05 M5** thử board → USB-UART → Linux Gateway thật 115200 8N1, một DATA JSON/s, giữ đúng temp, hum, pitch, roll, warn, tick, reason, dht11_data_ok, mpu6050_data_ok. Soak 2 giờ ổn định, mục tiêu 7.200 ±2 khung, p99 khoảng tick 950–1050 ms, 0 malformed/drop/reset, CSV khớp tick UART, kiểm NDJSON và biên RAM. Tách phiên lỗi sensor, nghẽn UART, reset và reconnect adapter, mỗi loại 10 lần. Lưu log và kết quả theo SHA.
6. **00 M6** chỉ đánh dấu đạt theo bằng chứng, cập nhật sơ đồ, bảng kết quả và demo có cả mất nguồn dữ liệu và phục hồi. Simon tự trình bày các câu sau.

## Câu hỏi tự giải thích

1. Vì sao Alive OK và heap 9.408 B vẫn có thể đi cùng StackLeft 0? Đo gì để kiểm tra vai trò của mPrint?
2. Vì sao 100/100 giao dịch khác 101/102 khung và 3,99 ms chưa phải giới hạn xấu nhất?
3. Ai sở hữu mail khi put lỗi, ai được thay đổi ACTIVE và vì sao cần đánh thức actuator trước log?
4. Làm sao phân biệt WHO_AM_I sai, BUSY và lỗi đọc G/A? dt sau khi nối lại nên xử lý thế nào?
5. Replay xác nhận điều gì và còn thiếu bằng chứng nào từ đường UART thật?
