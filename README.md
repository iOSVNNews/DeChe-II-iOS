# Đế Chế II trên iOS — bước kiểm tra dữ liệu

Mục tiêu là Definitive Edition. Đây là thư viện C++ và công cụ đọc
thư mục game có sẵn, không phải game chạy được hay IPA. Không kèm
dữ liệu Microsoft, không mở ISO và không chạy chương trình từ thư mục game.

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

Mốc kế tiếp: kiểm bằng thư mục cài DE chính thức, đọc quân/dân tộc/công nghệ,
rồi kiểm chứng một bản đồ và một đơn vị tương tác trên iOS trước khi build IPA.
