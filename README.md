# HTflash — biên dịch bấm-nút (không cần eVC4 / không cần cài gì)

Biên dịch `HTflash.c` → **`HTflash.exe`** (WinCE 6.0 ARM) để chạy trên màn Doosan
DX140W-ACE qua **USB-stick + Program Update**. Có 2 cách, chọn 1.

---

## ★ Cách 1 — GitHub Actions (chỉ dùng trình duyệt, KHÔNG cài gì trên máy)

1. Tạo tài khoản **github.com** (miễn phí) nếu chưa có.
2. Bấm **New repository** → đặt tên (vd `htflash`) → **Create**.
3. Bấm **uploading an existing file** → kéo thả toàn bộ file trong gói này
   (giữ nguyên thư mục `.github/workflows/`) → **Commit**.
4. Vào tab **Actions** → nếu hỏi, bấm **I understand... enable workflows**.
5. Chọn **Build HTflash.exe** bên trái → **Run workflow** → **Run**.
6. Chờ (lần đầu ~30-40 phút vì nó tự build trình biên dịch; lần sau vài phút).
   Khi xong có dấu ✓ → bấm vào lần chạy đó → kéo xuống **Artifacts** →
   tải **HTflash-exe** (trong đó có `HTflash.exe`).

Trong log bước **Verify PE** phải thấy `machine=0x01c0/0x01c2  subsystem=9` →
đúng file ARM WinCE. Nếu báo WARN thì gửi tôi dòng đó.

---

## ★ Cách 2 — Docker trên máy anh (1 lệnh, chạy offline sau khi build)

Cần cài **Docker Desktop**. Mở PowerShell trong thư mục gói này:

```
docker build -t htflash .
docker run --rm -v ${PWD}:/out htflash
```

→ `HTflash.exe` nằm ngay thư mục hiện tại. (Lần đầu build ~30-45 phút.)

---

## Sau khi có HTflash.exe — tạo USB (FAT32)

```
USB\DoosanVGPUpdate\update.inf
USB\DoosanVGPUpdate\BIN\GPProgramUpdate_CSM.exe   ← đổi tên từ HTflash.exe
```

Cắm USB vào **CN6** (qua đầu nối USB-A cái-cái) → cấp nguồn → Service menu
(giữ **1+2+6**, mật khẩu **1697**) → **Program Update** → tool hiện trên màn.

## Thứ tự chạy trên màn (quan trọng)

1. **[1] PROBE** trước tiên — chỉ liệt kê store/partition/sector, **không ghi gì**.
   Chụp màn hình gửi tôi để khóa đúng tên partition + sector size.
2. **[2] DUMP** — đọc U9/U10 ra `\HTDUMP\` trên USB. Chỉ đọc, **không brick**.
3. **[3] WRITE** — ghi vào NAND. **NGUY HIỂM**: chỉ làm khi đã có dump gốc và
   test trên **màn hi sinh**. Ghi dở = brick.

Nếu phím máy không khớp, bấm thử — tool in ra `VK=0x..`; gửi tôi 4-5 mã để khóa.
