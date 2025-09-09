#include <HardwareSerial.h>
#include <Audio.h>
#include <WiFi.h>
#include <driver/i2s.h>

const char* ssid = "2.4Ghz MK";
const char* password = "77777777";

#define I2S_DOUT 27
#define I2S_BCLK 26
#define I2S_LRC  25

Audio audio;

HardwareSerial sim800(1); 
#define SIM800_TX 17  
#define SIM800_RX 16  
#define SIM800_BAUD 9600

String incomingSMS = "";
bool testMode = true; 

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.print("connecting WiFi");

  int retry = 0;
  while (WiFi.status() != WL_CONNECTED && retry < 20) {
    delay(500);
    Serial.print(".");
    retry++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nConnected to WiFi!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nKết nối WiFi thất bại.");
  }
}

//Chuyển chữ số thành chữ
String digitToWord(int d) {
  switch (d) {
    case 0: return "không";
    case 1: return "một";
    case 2: return "hai";
    case 3: return "ba";
    case 4: return "bốn";
    case 5: return "năm";
    case 6: return "sáu";
    case 7: return "bảy";
    case 8: return "tám";
    case 9: return "chín";
  }
  return "";
}

//Đọc block 3 chữ số
String readBlock(int number) {
  String result = "";
  int tram = number / 100;
  int chuc = (number / 10) % 10;
  int donvi = number % 10;

  if (tram > 0) {
    result += digitToWord(tram) + " trăm ";
  }

  if (chuc > 1) {
    result += digitToWord(chuc) + " mươi ";
    if (donvi == 1) result += "mốt ";
    else if (donvi == 5) result += "lăm ";
    else if (donvi > 0) result += digitToWord(donvi) + " ";
  } else if (chuc == 1) {
    result += "mười ";
    if (donvi == 5) result += "lăm ";
    else if (donvi > 0) result += digitToWord(donvi) + " ";
  } else if (chuc == 0 && donvi > 0) {
    if (tram > 0) result += "linh ";
    if (donvi == 5 && tram > 0) result += "lăm ";
    else result += digitToWord(donvi) + " ";
  }

  return result;
}

//Hàm chính chuyển số thành chữ
String numberToVietnamese(long number) {
  if (number == 0) return "không đồng";

  String donvi[] = {"", " nghìn", " triệu", " tỷ"};
  String result = "";
  int unitIndex = 0;

  while (number > 0) {
    int block = number % 1000;
    if (block > 0) {
      String blockStr = readBlock(block);
      result = blockStr + donvi[unitIndex] + " " + result;
    }
    number /= 1000;
    unitIndex++;
  }

  result.trim();
  result += " đồng";
  return result;
}

//Hàm lọc số tiền từ SMS
String extractAmount(String msg) {
  msg.toLowerCase();

  // Tìm dấu "nhận", "da nhan" hoặc "+"
  int idx = msg.indexOf("nhận");
  if (idx == -1) idx = msg.indexOf("da nhan");
  if (idx == -1) idx = msg.indexOf("+");

  if (idx != -1) {
    String part = msg.substring(idx);

    // Tìm dãy số (có thể chứa dấu . hoặc ,) ngay sau đó
    String amountStr = "";
    bool started = false;
    for (int i = 0; i < part.length(); i++) {
      char c = part[i];
      if ((c >= '0' && c <= '9') || c == '.' || c == ',') {
        if (c != '.' && c != ',') amountStr += c;  // bỏ dấu . , nhưng giữ số
        started = true;
      } else {
        if (started) break;  // dừng khi hết chuỗi số
      }
    }

    if (amountStr.length() > 0) {
      long amount = amountStr.toInt();
      return "Đã nhận " + numberToVietnamese(amount);
    }
  }

  return "Không tìm thấy số tiền";
}


void setup() {
  Serial.begin(115200);
  connectWiFi();

  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  audio.setVolume(80);

  if (!testMode) {
    sim800.begin(SIM800_BAUD, SERIAL_8N1, SIM800_RX, SIM800_TX);
    delay(3000);
    Serial.println("Khởi động SIM800L...");
    sim800.println("AT+CMGF=1");
    delay(1000);
    sim800.println("AT+CNMI=1,2,0,0,0");
    delay(1000);
  }

  if (WiFi.status() == WL_CONNECTED) {
    audio.connecttospeech("Xin chào! Hệ thống khởi động thành công.", "vi");
  }
  Serial.println("Nhập tin nhắn để test:");
}


void loop() {
  audio.loop();

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi ngắt, thử kết nối lại...");
    connectWiFi();
  }

  //Serial Monitor 
  if (testMode && Serial.available()) {
    String testMsg = Serial.readStringUntil('\n');
    testMsg.trim();
    if (testMsg.length() > 0) {
      Serial.println("Tin nhắn giả lập: " + testMsg);
      String msg = extractAmount(testMsg);
      Serial.println("Phát loa: " + msg);
      audio.connecttospeech(msg.c_str(), "vi");
    }
  }

  //SMS thật từ SIM800L
  if (!testMode) {
    while (sim800.available()) {
      char c = sim800.read();
      incomingSMS += c;

      if (c == '\n') {
        Serial.println("SMS nhận được:");
        Serial.println(incomingSMS);

        if (incomingSMS.indexOf("+CMT") != -1) {
          int pos = incomingSMS.indexOf("\n", incomingSMS.indexOf("+CMT"));
          if (pos != -1) {
            String smsContent = incomingSMS.substring(pos);
            smsContent.trim();
            Serial.println("Nội dung SMS: " + smsContent);

            String msg = extractAmount(smsContent);
            Serial.println("Phát loa: " + msg);
            audio.connecttospeech(msg.c_str(), "vi");
          }
        }
        incomingSMS = "";
      }
    }
  }
}
