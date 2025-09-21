//=========================================== by Electrohobby channel on YouTube ===============================================//
//   - Выбираем плату "ESP32 Wrover Module"
//   - Выбираем в Partion Scheme "Huge APP (3MB No OTA)
//   - GPIO 0 и GND замыкаем перемычкой для заливки скетча
//   - После заливки скетча, нужно отключить контроллер и разомкнуть перемычку, для того чтоб ESP32 загрузилась в стадартном режиме и заработала наша программ
//================================================ #electrohobby on YouTube ====================================================//

#include "esp_camera.h"
#include "FS.h"                // SD Card ESP32
#include "SD_MMC.h"            // SD Card ESP32
#include <WiFi.h>
#include <WiFiClient.h>
#include "time.h"
#include "esp_timer.h"
#include "Arduino.h"
#include "soc/rtc_cntl_reg.h"  // Disable brownour problems
///#include "ESP32FtpServer.h"
///FtpServer ftpSrv;   //set #define FTP_DEBUG in ESP32FtpServer.h to see ftp verbose on serial

//#define FTP_DEBUG
//SD card options
/*
  #define SD_CS 5
  #define SDSPEED 40000000
*/



// Модель камеры
#define CAMERA_MODEL_AI_THINKER
#if defined(CAMERA_MODEL_AI_THINKER)
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22
#else
#error "Модель камеры не выбрана"
#endif

#define  HTTP_PORT              80
#define  SEND_NARODMON_DELAY    (60*1000*15)         // ms
const char *key =               "iqsfeup7";         // Put your API Key here "KEY"!!!
const char *ssid =              "211";             // Put your SSID here
const char *password =          "progresSbar14";          // Put your PASSWORD here
const char *ntpServer =         "pool.ntp.org";
const char *request_content = "--------------------------ef73a32d43e7f04d\r\n"
                              "Content-Disposition: form-data; name=\"%s\"; filename=\"%s.jpg\"\r\n"
                              "Content-Type: image/jpeg\r\n\r\n";

const char *request_end = "\r\n--------------------------ef73a32d43e7f04d--\r\n";
const long gmtOffset_sec =      7200;
const int daylightOffset_sec =  0;
unsigned long last_time_ms = 0, blink_ms = 0;
camera_fb_t * fb = NULL;
WiFiClient client;
//IPAddress server(185,245,187,136);
//=========================================================================================================//
//+++++++++++++++++++++++++++++++++++++ send image to narodmon.ru +++++++++++++++++++++++++++++++++++++++++//
//=========================================================================================================//
void update_image(void)
{
  char status[64] = {0};
  char buf[1024];
  struct tm timeinfo;

  fb = esp_camera_fb_get();
  if (!fb) Serial.println("Camera capture failed");
  ///  else
  ///    {
  last_time_ms = millis();//-(SEND_NARODMON_DELAY-30000);
  ///    }


  Serial.println("Get time");
  if (!getLocalTime(&timeinfo))
  {
    Serial.println("Failed to obtain time");
    snprintf(buf, sizeof(buf), request_content, key, String(millis()).c_str());
  }
  else
  {
    strftime(status, sizeof(status), "%Y%m%d%H%M%S", &timeinfo);
    /****
      Функция
      size_t strftime(
      char *restrict s, // указатель на выходную строку
      size_t max,    // максимальный размер выходной строки
      const char *restrict fmt, // указатель на строку формата
      const struct tm *restrict tmpt); // указатель на структуру tm
    ****/
    snprintf(buf, sizeof(buf), request_content, key, status);
  }


  // Path where new picture will be saved in SD Card
  String path = "/cam" + String(status) + ".jpg";
  fs::FS &fs = SD_MMC;
  Serial.printf("Picture file name: %s\n", path.c_str());
  /*
    Serial.println("*****************");
    Serial.println(String(status));
    Serial.println(String(status).substring(0,6));
    Serial.println(String(status).substring(6,14));
    Serial.println("******46465464645saf3455555555555555555555***********");
  */
  File file = fs.open(path.c_str(), FILE_WRITE);
  if (!file)
  {
    Serial.println("Failed to open file in writing mode");
  }
  else
  {
    file.write(fb->buf, fb->len); // payload (image), payload length
    Serial.printf("Saved file to path: %s\n", path.c_str());
    //    EEPROM.write(0, pictureNumber);
    //    EEPROM.commit();
  }
  file.close();


  Serial.println("Connect to narodmon");
  if (!client.connect("narodmon.ru", HTTP_PORT))
  {
    Serial.println("Connection failed");
    last_time_ms = millis() - (SEND_NARODMON_DELAY - 30000); //Повторное соединение через 30 сек
    return;
  }

  uint32_t content_len = fb->len + strlen(buf) + strlen(request_end);
  String request = "POST /post HTTP/1.1\r\n";
  request += "Host: narodmon.ru\r\n";
  request += "User-Agent: curl/7.67.0\r\n";
  request += "Accept: */*\r\n";
  request += "Content-Length: " + String(content_len) + "\r\n";
  request += "Content-Type: multipart/form-data; boundary=------------------------ef73a32d43e7f04d\r\n";
  request += "Expect: 100-continue\r\n";
  request += "\r\n";
  Serial.println(request);
  client.print(request);

  client.readBytesUntil('\r', status, sizeof(status));
  Serial.println(status);
  if (strcmp(status, "HTTP/1.1 100 Continue") != 0)
  {
    Serial.print("Unexpected response: ");
    client.stop();
    return;
  }
  Serial.print(buf);
  client.print(buf);

  uint8_t *image = fb->buf;
  size_t size = fb->len;
  size_t offset = 0;
  size_t ret = 0;
  Serial.println("start send image");
  ///    while (1)//почему то ошибка иногда была (зацикливание)
  {
    Serial.print("+");
    ret = client.write(image + offset, size);
    offset += ret;
    size -= ret;
    ///        if (fb->len == offset) break;
  }
  client.print(request_end);
  Serial.println(request_end);
  Serial.println("stop send image");
  client.find("\r\n");//Ждем

  bzero(status, sizeof(status));//0
  client.readBytesUntil('\r', status, sizeof(status));
  if (strncmp(status, "HTTP/1.1 200 OK", strlen("HTTP/1.1 200 OK")))
  {
    Serial.print("response: error");
    Serial.println(status);

    Serial.print(">>>>>>>>");
    while (client.available())
    {
      String line = client.readStringUntil('\r');
      Serial.print(line);
    }
    Serial.print("<<<<<<<<");

    client.stop();
    return;
  }
  else Serial.println("response: OK");

  if (!client.find("\r\n\r\n")) Serial.println("Invalid response");

  Serial.println("client.stop");
  client.stop();

  //return the frame buffer back to the driver for reuse
  ////    esp_camera_fb_return(fb);//Освобождение памяти выделенной для esp_camera_fb_get()
}

//=========================================================================================================//
//++++++++++++++++++++++++++++++++++++++++++++++ setup ++++++++++++++++++++++++++++++++++++++++++++++++++++//
//=========================================================================================================//
void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); //disable brownout detector

  Serial.begin(115200);
  Serial.setDebugOutput(false);

  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;//20000000
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_SXGA;
  config.jpeg_quality = 10;//10
  config.fb_count = 2;

  // Camera init
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x", err);
    return;
  }

  //Serial.println("Starting SD Card");
  if (!SD_MMC.begin()) {
    Serial.println("SD Card Mount Failed");
    //    return;
  }
  ///else ftpSrv.begin("","");    //username, password for ftp.  set ports in ESP32FtpServer.h  (default 21, 50009 for PASV)
  uint8_t cardType = SD_MMC.cardType();
  if (cardType == CARD_NONE) {
    Serial.println("No SD Card attached");
    //    return;
  }



  sensor_t * s = esp_camera_sensor_get();
  /*
    s->set_brightness(s, 0);     // -2 to 2
    s->set_contrast(s, 0);       // -2 to 2
    s->set_saturation(s, 0);     // -2 to 2
    s->set_special_effect(s, 0); // 0 to 6 (0 - No Effect, 1 - Negative, 2 - Grayscale, 3 - Red Tint, 4 - Green Tint, 5 - Blue Tint, 6 - Sepia)
    s->set_whitebal(s, 1);       // 0 = disable , 1 = enable
    s->set_awb_gain(s, 1);       // 0 = disable , 1 = enable
    s->set_wb_mode(s, 0);        // 0 to 4 - if awb_gain enabled (0 - Auto, 1 - Sunny, 2 - Cloudy, 3 - Office, 4 - Home)
    s->set_exposure_ctrl(s, 1);  // 0 = disable , 1 = enable
    s->set_aec2(s, 0);           // 0 = disable , 1 = enable
    s->set_ae_level(s, 0);       // -2 to 2
    s->set_aec_value(s, 600);    // 0 to 1200
    s->set_gain_ctrl(s, 1);      // 0 = disable , 1 = enable
    s->set_agc_gain(s, 0);       // 0 to 30
    s->set_gainceiling(s, (gainceiling_t)0);  // 0 to 6
    s->set_bpc(s, 0);            // 0 = disable , 1 = enable
    s->set_wpc(s, 1);            // 0 = disable , 1 = enable
    s->set_raw_gma(s, 1);        // 0 = disable , 1 = enable
    s->set_lenc(s, 1);           // 0 = disable , 1 = enable
  */
  s->set_hmirror(s, 1);        // 0 = disable , 1 = enable
  /*
    s->set_vflip(s, 0);          // 0 = disable , 1 = enable
    s->set_dcw(s, 1);            // 0 = disable , 1 = enable
    s->set_colorbar(s, 0);       // 0 = disable , 1 = enable
  */

  // Wi-Fi connection
  //  WiFi.begin(ssid, password);
  pinMode(33, OUTPUT);
  while (WiFi.status() != WL_CONNECTED)
  {
    WiFi.begin(ssid, password);
    digitalWrite(33, LOW);
    delay(300);
    digitalWrite(33, HIGH);
    delay(4700);
    Serial.print(".");/*digitalWrite(33, !digitalRead(33));*/
  }
  Serial.println();
  Serial.println("WiFi connected");
  Serial.println(WiFi.localIP());
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);

  // WiFi.setAutoConnect(true);
  // WiFi.setAutoReconnect(true);
  Serial.println(WiFi.getAutoConnect());//0
  Serial.println(WiFi.getAutoReconnect());//1
}
//=========================================================================================================//
//+++++++++++++++++++++++++++++++++++++++++++++ main ++++++++++++++++++++++++++++++++++++++++++++++++++++++//
//=========================================================================================================//
void loop()
{
  ///ftpSrv.handleFTP();        //make sure in loop you call handleFTP()!!
  if (WiFi.status() != WL_CONNECTED)
  {
    Serial.println (WiFi.status());
    while (WiFi.status() != WL_CONNECTED)
    {
      WiFi.disconnect();
      //WiFi.mode(WIFI_STA);
      WiFi.begin(ssid, password);
      Serial.print(":");
      digitalWrite(33, !digitalRead(33));
      delay(5000);
    }
    Serial.println("WiFi connected");
    Serial.println(WiFi.localIP());
  }

  //пришло время отправки
  if (millis() - last_time_ms  > SEND_NARODMON_DELAY || (last_time_ms == 0 && millis() > 15000))
  {
    update_image();
    //return the frame buffer back to the driver for reuse
    esp_camera_fb_return(fb);//Освобождение памяти выделенной для esp_camera_fb_get()
//    fb = NULL;

  }

  if (millis() - blink_ms  > 2000)
  {
    blink_ms = millis();
    if ((last_time_ms + SEND_NARODMON_DELAY - millis()) / 1000 < 100) Serial.println((last_time_ms + SEND_NARODMON_DELAY - millis()) / 1000);
      else Serial.print("*");
    //Serial.printf(" Lowest level of free heap since boot:\t%d (bytes)\n", ESP.getMinFreeHeap());
    digitalWrite(33, !digitalRead(33));
  }
}
