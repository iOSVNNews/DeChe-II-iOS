# Đế Chế II trên iOS — bản thử kỹ thuật

Mục tiêu là Definitive Edition. Repo có bộ đọc dữ liệu C++ và mã nguồn
màn thử iPhone/iPad, chưa phải bản game chơi được một trận hoàn chỉnh.
Không kèm dữ liệu Microsoft, không mở ISO và không chạy chương trình
từ thư mục game.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
build/deche2-probe "/đường/dẫn/thư-mục-cài-AoE-II"
```

Thư viện kiểm tra đúng vị trí DAT của DE, HD và The Conquerors, không tự lẫn
các bộ. Nó đọc luồng DEFLATE với giới hạn kích thước và kiểm tra phiên
bản cấu trúc ở đầu DAT. Phiên bản cấu trúc không phải số build hay danh sách
DLC. Kết quả thành công không có nghĩa là đã chạy được engine, đủ tài nguyên,
hoặc đọc được toàn bộ bảng quân/công nghệ. Các ca test dùng dữ liệu tự tạo.

Tham khảo:
- [Dấu nhận biết DE của openage](https://github.com/SFTtech/openage/blob/master/cfg/converter/games/de2/version_hashes.toml)
- [Dấu nhận biết HD](https://github.com/SFTtech/openage/blob/master/cfg/converter/games/hd/version_hashes.toml) và [The Conquerors](https://github.com/SFTtech/openage/blob/master/cfg/converter/games/aoc/version_hashes.toml)
- [genieutils-py: phiên bản cấu trúc DAT của DE](https://github.com/SiegeEngineers/genieutils-py)

Mốc kế tiếp: đưa cơ chế thử vào một trận offline, nối trạng thái công trình,
va chạm và luật thắng/thua. Kiểm tra IPA ký thật trên iPhone trước khi
khẳng định trải nghiệm trên thiết bị.

## Chia gói dữ liệu để chuyển riêng

Chỉ dùng với gói ZIP bạn được quyền sử dụng hoặc chia sẻ. Không đính
kèm các part này vào repo hay IPA. Công cụ chưa trích xuất ZIP hoặc
cài dữ liệu vào app.

```sh
python3 tools/data_parts.py split ./DuLieu-DE.zip ./data-parts
python3 tools/data_parts.py join ./data-parts ./DuLieu-DE-ghep.zip
```

Mặc định **3.800.000.000 byte/part**, dưới giới hạn 4 GB của
[Telegram Premium](https://telegram.org/faq_premium). Dùng
`--max-bytes 1900000000` nếu tài khoản tải lên có giới hạn 2 GB.
Chuyển `manifest.json` cùng tất cả `data.partNNNN` vào một thư mục.
Công cụ kiểm tra kích thước và SHA-256 từng part lẫn cả ZIP; không
đổi hoặc ghi đè file ZIP đã có. Dung lượng trống lúc ghép phải đủ để
chứa ZIP đầu ra bên cạnh các part. SHA-256 phát hiện hỏng dữ liệu, không
xác thực người phát hành manifest.

## Thử nhập ZIP sau khi ghép

Bản thử Linux có thư viện C++ và lệnh nhập data, cần libarchive cùng zlib.
Chưa nối vào màn chọn tệp của ứng dụng iOS.

```sh
cmake -S . -B build-import -DDECHE2_WITH_ZIP_IMPORT=ON
cmake --build build-import
ctest --test-dir build-import --output-on-failure
build-import/deche2-install ./DuLieu-DE-ghep.zip ./Data-DE-v1
```

ZIP phải bắt đầu với thư mục `resources/` và có DAT của DE. Không đưa
file cài đặt PC vào ZIP. Lệnh giải nén từng khối, kiểm tra CRC của ZIP,
không nhận link hoặc trùng tên khác hoa/thường, và chỉ đổi tên thư mục
tạm thành phiên bản mới sau khi DAT đạt kiểm tra. Nó không ghi đè bản cũ.
Chỉ chạy với thư mục đích do ứng dụng/người dùng quản lý. Kết quả thành
công không xác nhận bản game đã đủ sprite, âm thanh hay chạy được.

### Kiểm tra sprite Definitive Edition

`deche2-sld --frames path/to/unit_x1.sld` kiểm tra bảng frame SLD v4,
đọc kích thước, điểm neo có dấu và các lớp theo từng frame. Công cụ từ chối
tệp cắt cụt, phiên bản chưa hỗ trợ và lớp vượt quá kích thước tệp.
Đây là bộ kiểm tra cấu trúc theo [tài liệu định dạng của openage](https://github.com/SFTtech/openage/blob/master/doc/media/sld-files.md),
chưa dựng hình. Repo không kèm sprite gốc.

`deche2-sld --pam 0 path/to/unit_x1.sld > frame.pam` xuất ảnh RGBA của
lớp hình chính ở frame được chọn. Đọc lại các khung trước khi cần, kể cả
khi vùng ảnh dịch chuyển. Chưa ghép bóng, lớp màu người chơi hay phát hoạt
ảnh trong game.

Dùng `--pam-shadow` thay cho `--pam` để kiểm tra bóng. Chế độ xem trước
đặt bóng đen theo độ đậm BC4 bên dưới lớp hình chính, chưa đối chiếu màu bóng
với hình dựng của game PC. Màu theo phe được xem riêng bằng tùy chọn dưới đây.

`deche2-sld --pam-team 0 palette.rgb unit_x1.sld > frame.pam` xem trước
màu theo phe với bảng RGB 256 màu tự cung cấp (768 byte, mỗi màu R/G/B).
Chỉ pixel được đánh dấu trong lớp màu theo phe mới đổi; màu gốc và bóng
giữ riêng. Chưa đọc bảng màu gốc từ game hay gán phe trong trận.

Bộ đọc nhận cả hai dạng header v4 đã quan sát được, gồm dạng ngắn 14 byte
ở một số công trình và dạng 16 byte quen thuộc ở nhiều đơn vị.

### Thử đơn vị di chuyển trên lưới mẫu

`python3 tools/movement_probe.py build/deche2-sld idle_x1.sld walk_x1.sld movement.png`
xuất APNG thử một đơn vị đứng → đi qua hai đoạn → đứng. Thử với các khung
cùng hướng bằng `--walk-start` và `--walk-count`. Dấu vàng chỉ điểm neo
trên mặt đất để thấy khung đổi kích thước hoặc điểm neo không làm đơn vị giật.
Lưới và đường đi là mẫu kiểm thử, không phải bản đồ hay cơ chế di chuyển của game.

### Thử tìm đường theo địa hình

`deche2-route terrain.d2g 155 10 157 10` trả về từng tọa độ trên đường đi.
D2G1 là mặt nạ thử nghiệm: 4 byte `D2G1`, chiều rộng và cao uint16
little-endian, rồi mỗi ô một byte (1 đi được, 0 bị chặn), x tăng trước y.
Chỉ hỗ trợ di chuyển bốn hướng cho một đơn vị đơn ô, không mô phỏng va chạm
giữa các quân, kích thước công trình, hoặc toàn bộ luật đi lại của bản PC.

Tạo mặt nạ D2G1 từ DAT và bản đồ DE **của bạn** bằng công cụ kiểm thử máy tính:

```sh
python -m pip install genieutils-py==0.1.2 AoE2ScenarioParser==0.9.9
python tools/de_route_mask.py empires2_x2_p1.dat scenario.aoe2scenario terrain.d2g --civ Vietnamese --unit 1129
```

Script không chạy game, không ghi đè tệp cũ và không xuất nguyên bản đồ.
Nó chỉ dùng trọng số địa hình dương trong DAT làm điều kiện đi thử;
các quy tắc đường đi khác của game chưa được mô phỏng.

Lớp C++ `UnitMotion` nhận lệnh đi và cập nhật vị trí theo nhịp cố định.
Lệnh đổi hướng giữa một ô không kéo quân giật về điểm xuất phát; lệnh
đến ô cấm không hủy đường đi đang thực hiện. Đây là mô phỏng một đơn vị,
chưa có giao diện điều khiển và chưa dùng tốc độ gốc cho từng loại quân.

`deche2-route --replay terrain.d2g 155 10 move 157 10 tick 8 stop tick 8`
chạy chuỗi lệnh kiểm thử. Mỗi dòng ghi lệnh, đã chấp nhận (0/1), x, y
(theo 1/16 ô) và trạng thái đang đi (0/1). Lệnh dừng giữa ô cho đơn vị
đi hết phần đường đang bước rồi dừng; chưa phải chế độ phát lại trận đấu.

`IsoCamera` chuyển điểm chạm thành ô lưới thử nghiệm, kể cả khi đổi vị trí
camera hoặc phóng to. Chạm ngoài bản đồ hay vào ô cấm không hủy lệnh hiện
tại. Phần này chỉ áp dụng cho mặt phẳng, chưa tính độ cao hoặc nối vào iOS.

### Bản thử điều khiển iPhone/iPad

Thư mục `ios/` là màn QA riêng: chạm để đi, kéo để xem bản đồ, chụm hai
ngón để zoom, bấm **Dừng** để hủy phần đường còn lại. **Mở D2G** nhận
mặt nạ trích xuất từ data của người chơi. Nếu không chọn tệp, màn thử dùng
lưới nhỏ tự tạo, không nhúng bất kỳ bản đồ hay sprite gốc nào.

Bản mẫu tạo tối đa năm quân ở các ô liên thông. Chạm một quân để chọn
riêng, giữ để thêm/bỏ chọn, hoặc bấm **Chọn hết**. Chạm đất ra lệnh cho
nhóm; mỗi quân nhận một đích gần nhau nhưng khác ô. **Dừng** chỉ tác động
quân đang chọn. Đây chưa phải hệ thống đội hình và va chạm đầy đủ.

Trên máy có Xcode:

```sh
cmake -S ios -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0
open build-ios/DeCheIIMovement.xcodeproj
```

GitHub Actions đóng gói bản QA **chưa ký** trong Artifacts nếu build thành
công. Tệp đó chưa cài trực tiếp lên iPhone; không phải một bản phát hành.
Nút **Mở SLD** nhận tệp cục bộ cho tư thế **Đứng** và **Đi**. Bản thử
xoay cung mây DE x1 đúng tên gốc theo bốn hướng của lưới chéo. Mỗi hướng
giữ 15 mẫu mỗi tư thế và neo của từng khung; các quân dùng chung hình.
Thứ tự góc theo [RTS Museum](https://www.rtsmuseum.com/docs/en/aoe2-formats);
chưa đối chiếu chuyển động trực tiếp trong game PC. Tệp SLD khác chỉ thử
khung đầu. Chưa tính độ cao hoặc mô phỏng một trận đấu.

## Thử kinh tế (mã nguồn QA)

Bản thử iOS có mục **Thử kinh tế** trên một bản đồ giả lập, không cần
data game: dân tới bụi quả, mang lương về nhà chính và dùng lương để
tạo dân. Chỉ cộng lương khi nộp; chỉ trừ phí một lần khi nhận lệnh tạo
dân. Nếu lối ra bị chặn, hàng đợi giữ nguyên thay vì tạo dân chồng ô.
Đây là số liệu thử nghiệm, không phải bảng cân bằng Definitive Edition.
Nút **Về quân** trên bản đồ lấy đúng vị trí hiện tại của quân đã chọn,
giữ mức zoom và không thay đổi lệnh. Khoảng thời gian ứng dụng ở nền
không được tính bù vào bước mô phỏng.

Các tập WinRAR dùng để lưu/chuyển data PC không phải định dạng nhập của
bản thử iOS. Các bộ chọn D2G/SLD vẫn dùng tệp QA riêng. Repo này không
chứa asset thương mại hay tệp cài đặt.

## Trận thử ngoại tuyến

Mục **Trận thử** dùng một bản đồ tổng hợp nhỏ: chạm quân xanh để chọn,
chạm đất để đi, chạm quân đỏ để đánh hoặc dùng **Đánh gần**. Dân có thể
thu lương và nộp nhà chính. Khi xây xong nhà lính, dùng 50 lương tạo một quân.
Quân ra ở ô trống cạnh nhà lính; nếu mọi lối ra bị chặn, lệnh đã trả phí vẫn chờ. AI thử nghiệm
tấn công sau khoảng chuẩn bị; trận dừng khi một hoặc cả hai bên hết
quân chiến đấu. **Chơi lại** tạo trạng thái mới. Không cần dữ liệu ngoài
để chạy bản đồ mặc định. Nếu đã **Mở D2G**, mục **Trận thử** lấy mặt nạ
địa hình đó, đặt quân và điểm tài nguyên mẫu trên vùng đất liên thông,
và hỗ trợ kéo, zoom, **Về quân**. Không nạp quân hay mục tiêu do tác giả
chiến dịch gốc đặt. Nếu không tìm được vùng đủ rộng, app báo thay vì
âm thầm đổi sang bản đồ mẫu.

Đây là trận QA, không phải chế độ chiến dịch, đối kháng mạng hay luật
Definitive Edition. Có thử đặt một nhà lính 2×2 cạnh dân, chặn ô và tính gỗ một lần.
Chưa có cây công trình, va chạm đầy đủ, tầm xa hoặc cân bằng gốc.

### Gói dữ liệu thử D2P1 (cục bộ)

Gói D2P1 mở đồng thời một mặt nạ D2G1 và hai hình động cung mây x1 tại màn thử di chuyển; không đóng gói data DE vào IPA. Tạo gói từ các tệp đã có trên máy bằng:

```sh
node tools/make_movement_pack.cjs MAP.d2g u_arc_rattanarcher_idleA_x1.sld u_arc_rattanarcher_walkA_x1.sld MAP.d2p
```

Chép tệp D2P vào ứng dụng Tệp rồi dùng **Mở gói D2P**. Hai clip chỉ hiển thị ở màn di chuyển. **Trận thử** dùng địa hình đã mở với đơn vị và luật thử, không phải chiến dịch gốc. D2P1 không nhập toàn bộ thư mục DE, không thay thế các bộ lưu RAR, và không phải tệp phát hành. Không đưa các gói chứa tài nguyên game lên repo.
