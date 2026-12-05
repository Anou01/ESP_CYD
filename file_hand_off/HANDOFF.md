# HANDOFF — CYD_PayQR (ບັນທຶກສົ່ງຕໍ່ໃຫ້ session ໃໝ່)

> ອ່ານໄຟລ໌ນີ້ກ່ອນ ຖ້າເປີດ Claude Code ໃໝ່ໃນໂຟລເດີ້ນີ້. ຜູ້ໃຊ້ຂຽນ/ສັ່ງເປັນພາສາໄທ.
> ອັບເດດ: 2026-12-05. Firmware ປັດຈຸບັນ: **v2.2.0**.

---

## 1. ໂປຣເຈັກນີ້ຄືຫຍັງ

เครื่องรับเงิน QR บน **ESP32 CYD** (ESP32-2432S028R, จอสัมผัส ILI9341, CH340) สำหรับร้านค้าในลาว
- สกุลเงิน **กีบ (LAK)**, จอแนวนอน, เน้นให้ **ผู้สูงอายุ/คนไม่คล่องเทคฯ ใช้ง่าย**
- มี **เสียงพูดลาว (เสียงเจ้าของเอง)** อยู่บน SD
- สลับ **payment gateway** ได้โดยไม่แก้โค้ด (เป็น JSON profile)
- ตอนนี้ใช้ **PhaJay sandbox** (ธนาคาร BCEL) เพราะเจ้าของยังไม่มี KYC

**ตำแหน่ง/การต่อ:**
- โปรเจกต์: `D:\PlatformIO\CYD_PayQR`
- บอร์ดต่อผ่าน **COM8** (auto-detect)
- IP บน LAN: **192.168.100.203** (เปิดหน้า admin ที่ `http://192.168.100.203`)
- PlatformIO env: `cyd`, Arduino core 2.0.17, partition `min_spiffs`

---

## 2. ทำอะไรไปแล้ว (เสร็จ + verify บนบอร์ดจริง)

1. **ฟอนต์จอ** → เปลี่ยนเป็น **Phetsarath OT** (bitmap สร้างจาก `tools/lao_bitmaps.ps1`)
2. **หน้าจอ keypad** → ปุ่มตัวเลขใหญ่ขึ้น, เอาปุ่มจำนวนเงินสำเร็จรูป (10k/20k/50k) ออก
3. **จอสัมผัสกดแล้วสลับซ้าย-ขวา** → แก้ด้วย calibrate 4 จุด + จุดเช็คที่ 5 (NVS key `cal_l2`)
4. **"จ่ายแล้วไม่ขึ้นว่าได้เงิน"** → PhaJay sandbox เช็คสถานะ (`check-transaction/status`)
   คืน `PAYMENT_NOT_FOUND` เสมอ → เลยใช้ **Socket.IO push** แทน (`src/realtime.cpp`)
   - verify แล้ว: บิล 000013–000019 ขึ้นว่าจ่ายแล้วผ่าน push, `push=1`
5. **หน้า admin ใหม่** (`src/web_page.h`, ~55KB) ลาว+อังกฤษ, 5 แท็บ, มีปุ่มสลับภาษา `ລາວ/EN`
   (หรือ `?lang=en`), โทนสี indigo/marigold/jade, ลายทอ "สิ่นแหม่" ด้วย CSS
6. **เตรียมต่อ POS/ระบบอื่น** (backend ใน `src/net.cpp`):
   - API key ผ่าน header `X-Api-Key` หรือ `?token=` (= `cfg.apiToken`) ใช้ได้เฉพาะคำสั่งขาย
   - endpoints: `POST /api/sale` (รับ `amount`,`order`), `/api/state`, `/api/cancel`,
     `/api/confirm`, `/api/history`, CSV
   - เปิด **CORS** (`server.enableCORS(true)` + OPTIONS 204)
   - webhook: ถ้าตั้ง `notifyUrl` เครื่องจะ POST JSON ไปเมื่อสถานะเปลี่ยน (จ่าย/หมดเวลา/ยกเลิก)
   - verify แล้ว end-to-end: sale order POS-TEST-1 → ยกเลิก → webhook ส่งถึงพร้อม X-Api-Key
7. **วิธีเพิ่ม gateway ใหม่** อยู่ในแท็บ Payments + ตัวอย่างใน `gateway-examples/`

---

## 3. กำลังทำอยู่ / ค้างอยู่ (เรื่องปัจจุบัน)

### ก. ช่องโหว่ PhaJay (responsible disclosure)
- รายละเอียดเต็มใน **[SECURITY-PhaJay.md](SECURITY-PhaJay.md)** — อ่านไฟล์นั้น
- สรุป: Socket.IO ของ PhaJay broadcast ข้อมูลทุกร้านไปทุกเครื่อง (secret key + PII ลูกค้าหลุด)
- ฝั่งเราป้องกันตัวเองแล้ว (`src/realtime.cpp` ทิ้ง event ร้านอื่น, match ด้วย transactionId)
- **ค้าง:** เจ้าของจะ run สคริปต์พิสูจน์เองก่อน แล้วค่อยแจ้ง PhaJay (`info@phapay.com`)
  - สคริปต์: `tools/phajay_leak_check.js` (เจ้าของเขียนรุ่น monitor ของตัวเองด้วย)
  - **สำคัญ:** ตอนทดสอบจริงต้องชี้ URL ไป `https://payment-gateway.phajay.co`
    ไม่ใช่ `127.0.0.1` และต้องมี scheme (`https://`) นำหน้า
  - ยังไม่ได้ร่างข้อความแจ้ง PhaJay (ลาว/อังกฤษ) — เจ้าของอาจให้ทำทีหลัง
- ⚠️ **อย่าใส่ production key** จนกว่า PhaJay จะแก้ ใช้แต่ sandbox/test key

### ข. หน้า admin ใหม่ — ยังไม่ได้ดูบนของจริง
- ภาพที่เคยรีวิวมาจาก **mock server** (`admin_preview.html` + Python) ไม่ใช่บอร์ดจริง
- ยังไม่ได้เปิดหน้าใหม่บนมือถือ/บนบอร์ดจริง เพราะ **ไม่รู้รหัส admin**
- ควรให้เจ้าของเปิด `http://192.168.100.203` บนมือถือแล้วบอกว่าตรงไหนดูแปลก

---

## 4. ของต้องรู้ / กับดัก (gotchas)

- **ไฟล์หลงที่ root: `srclao_text.h`** — น่าจะพิมพ์ผิดจาก `src/lao_text.h`
  (ตัวจริงอยู่ที่ `src/lao_text.h` แล้ว) ควรเช็คแล้วลบตัวหลงทิ้ง
- **โฟลเดอร์นี้ยังไม่ใช่ git repo** (`git init` ยังไม่ได้ทำ)
- **ฟอนต์ Phetsarath** ตัวอักษร Latin เป็น serif → ในหน้าเว็บต้องวางฟอนต์ Latin ไว้หน้า stack
- **Noto Sans Lao** ไม่มี `= + .` และ glyph Latin → ตอนสร้าง bitmap ใช้ run-splitting กับ Segoe UI
- **regenerate bitmap ลาว:** `pwsh tools/lao_bitmaps.ps1 -Font phetsarath` (ไฟล์ UTF-8 BOM)
- **เวลา set config ผ่าน serial:** คำสั่ง `set {json}` ทาง Serial Monitor; `status` ดูสถานะ
- **touch ทดสอบ:** คำสั่ง serial `touch-test` (raw → พิมพ์ลงจอ 20 วิ)
- **SD card** ที่ใช้รายงานขนาด ~2TB → น่าจะของปลอม เจ้าของรู้แล้ว
- **PowerShell ตัวแปร case-insensitive** → เคยชน `$Font`/`$font`, ใน script ใช้ `$fnt`
- **อย่าพิมพ์ key/password ของเจ้าของ** ออกมา และอย่าส่งไป service ภายนอก

---

## 5. แผนที่ไฟล์ (src/)

| ไฟล์ | หน้าที่ |
|---|---|
| `main.cpp` | boot, เรียก `realtime::begin()`, คำสั่ง serial (`status`,`set`,`touch-test`) |
| `ui.cpp/.h` | จอ: keypad, QR, calibrationLoop, touchLoop, hitTest |
| `touch.cpp/.h` | XPT2046 bit-bang, `map()`, `calibrate()`, `refine()`, NVS `cal_l2` |
| `payment.cpp/.h` | สถานะการขาย, worker poll, `start(amount,err,order)`, `markPaid`, `notifyPos` webhook |
| `realtime.cpp/.h` | Socket.IO push (PhaJay) core 0, ทิ้ง event ร้านอื่น |
| `gateway.cpp/.h` | JSON gateway profiles (phajay-sandbox/phajay/bank-qr + SD `/gateways`) |
| `net.cpp/.h` | web server, REST API, `authPos()` (X-Api-Key), CORS, `/api/*` |
| `web_page.h` | หน้า admin ลาว/EN 5 แท็บ (inline HTML) |
| `config.cpp/.h` | config struct, `apiToken`, `notifyUrl`, `toJson` |
| `audio/voice_data/lao_*` | เสียงลาว + เลขลาว |

**tools/:** `lao_bitmaps.ps1` (สร้างฟอนต์), `*_voice.py` (เสียง), `phajay_leak_check.js` (ทดสอบช่องโหว่)

---

## 6. ขั้นต่อไปที่เป็นไปได้ (เจ้าของจะเลือกเอง)

1. เปิดหน้า admin ใหม่บนมือถือจริง แล้วเก็บจุดที่ต้องปรับ
2. run `phajay_leak_check.js` ชี้ server จริง → ถ้าเห็นจริง แจ้ง PhaJay + ร่างข้อความแจ้ง
3. ลบไฟล์หลง `srclao_text.h`
4. `git init` + commit แรก (ถ้าเจ้าของอยากเก็บประวัติ)
5. งานอื่นบนเครื่องตามที่เจ้าของสั่ง

---

## 7. วิธีคุยกับเจ้าของ

- เจ้าของเขียน/สั่งเป็น **ภาษาไทย** → ตอบไทย
- ร้านอยู่ลาว → ข้อความบนเครื่อง/เว็บเป็น **ลาว + อังกฤษ**
- verify บน hardware ได้ผ่าน **serial (COM8)** และ **HTTP บน LAN** (192.168.100.203)
- secret key / WiFi password เจ้าของกรอกเอง — **ไม่เคยให้ไว้ อย่าถามเอา อย่าพิมพ์ออกมา**
