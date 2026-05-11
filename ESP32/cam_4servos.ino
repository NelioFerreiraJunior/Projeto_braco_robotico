#include "esp_camera.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>

// ================= WIFI =================
const char* ssid = "robcam";
const char* password = "robcamESP32";

IPAddress local_IP(192, 168, 1, 90);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);

// ================= SERVIDORES =================
WebServer streamServer(80);
AsyncWebServer controlServer(81);
AsyncWebSocket ws("/ws");

// ================= SERVOS =================
#define SERVO1 32
#define SERVO2 33
#define SERVO3 14
#define SERVO4 12

// Canais LEDC
#define LEDC_CHAN_SERVO1 1
#define LEDC_CHAN_SERVO2 2
#define LEDC_CHAN_SERVO3 3
#define LEDC_CHAN_SERVO4 4

// ================= FUNÇÕES DOS SERVOS (Core 3.x) =================
void setupServo(int pin, int channel) {
  // Core 3.x: ledcAttach já configura tudo em um único comando
  ledcAttach(pin, 50, 16);  // pino, frequência, resolução
  // Salvar o canal para uso posterior
  // Precisamos armazenar qual canal está em cada pino
}

// Variáveis para mapear pino -> canal
int pinToChannel[40] = {0};  // Inicializar com 0

void setServoAngle(int pin, int angle) {
  // Converter ângulo (0-180) para duty cycle (500-2400 microsegundos)
  // Para 50Hz: período = 20000us
  int duty = map(angle, 0, 180, 500, 2400);
  // Converter microsegundos para duty cycle
  int dutyCycle = (duty * 65535) / 20000;
  ledcWrite(pin, dutyCycle);
}

// ================= PINOS CAMERA =================
#define PWDN_GPIO_NUM  -1
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM  21
#define SIOD_GPIO_NUM  26
#define SIOC_GPIO_NUM  27

#define Y9_GPIO_NUM    35
#define Y8_GPIO_NUM    34
#define Y7_GPIO_NUM    39
#define Y6_GPIO_NUM    36
#define Y5_GPIO_NUM    19
#define Y4_GPIO_NUM    18
#define Y3_GPIO_NUM    5
#define Y2_GPIO_NUM    4

#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM  23
#define PCLK_GPIO_NUM  22

// ================= CAMERA =================
void initCamera() {
  camera_config_t config;

  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;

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

  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;

  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;

  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  config.frame_size = FRAMESIZE_QVGA;
  config.jpeg_quality = 12;
  config.fb_count = 2;
  config.fb_location = CAMERA_FB_IN_PSRAM;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Erro câmera: 0x%x", err);
  }
  sensor_t * s = esp_camera_sensor_get();

  if (s) {
    s->set_vflip(s, 1);     // inverte vertical (muito comum precisar)
    s->set_hmirror(s, 1);   // espelha horizontal

    // opcional (ajuste fino)
    // s->set_brightness(s, 1);
    // s->set_contrast(s, 1);
  }
}

// ================= STREAM =================
void handleStream() {
  WiFiClient client = streamServer.client();

  client.println("HTTP/1.1 200 OK");
  client.println("Content-Type: multipart/x-mixed-replace; boundary=frame");
  client.println();

  while (client.connected()) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) continue;

    client.printf("--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", fb->len);
    client.write(fb->buf, fb->len);
    client.print("\r\n");

    esp_camera_fb_return(fb);
    delay(30);
  }
}

// ================= WEBSOCKET =================
void onWS(AsyncWebSocket *server, AsyncWebSocketClient *client,
          AwsEventType type, void *arg, uint8_t *data, size_t len) {

  if (type == WS_EVT_DATA) {
    String msg = "";
    for (int i = 0; i < len; i++) msg += (char)data[i];

    int servo, pos;
    sscanf(msg.c_str(), "%d:%d", &servo, &pos);
    pos = constrain(pos, 0, 180);

    Serial.printf("Servo %d -> %d°\n", servo, pos);

    switch (servo) {
      case 1: setServoAngle(SERVO1, pos); break;
      case 2: setServoAngle(SERVO2, pos); break;
      case 3: setServoAngle(SERVO3, pos); break;
      case 4: setServoAngle(SERVO4, pos); break;
    }
  }
}

// ================= HTML =================
void handleRoot() {
  streamServer.send(200, "text/html",
    "<!DOCTYPE html>"
    "<html>"
    "<head>"
    "<meta name='viewport' content='width=device-width, initial-scale=1.0'>"
    "<style>"
    "body { margin:0; background:black; overflow:hidden; }"

    /* container do vídeo */
    ".container { position:relative; width:100vw; height:100vh; }"

    /* imagem da câmera */
    "img { "
    "position:absolute;"
    "top:50%;"
    "left:50%;"
    "width:100vh;"     //  usa altura como largura
    "height:100vw;"    //  usa largura como altura
    "transform: translate(-50%, -50%) rotate(90deg);"  //  gira pra direita
    "object-fit:cover;"
    "}"

    /* mira */
    ".crosshair {"
    "position:absolute;"
    "top:50%;"
    "left:50%;"
    "transform:translate(-50%, -50%);"
    "color:red;"
    "font-size:40px;"
    "font-weight:bold;"
    "pointer-events:none;"
    "}"

    "</style>"
    "</head>"

    "<body>"
    "<div class='container'>"
    "<img src='/stream'>"
    "<div class='crosshair'>+</div>"
    "</div>"
    "</body>"
    "</html>"
  );
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
  Serial.println("Iniciando...");

  // WIFI
  WiFi.config(local_IP, gateway, subnet);
  WiFi.begin(ssid, password);
  WiFi.setSleep(false);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi OK!");
  Serial.println(WiFi.localIP());

  // SERVOS com Core 3.x
  ledcAttach(SERVO1, 50, 16);
  ledcAttach(SERVO2, 50, 16);
  ledcAttach(SERVO3, 50, 16);
  ledcAttach(SERVO4, 50, 16);
  
  setServoAngle(SERVO1, 90);
  setServoAngle(SERVO2, 90);
  setServoAngle(SERVO3, 90);
  setServoAngle(SERVO4, 90);
  
  delay(500);
  Serial.println("Servos OK!");

  // CAMERA
  initCamera();
  Serial.println("Camera OK!");

  // SERVIDORES
  streamServer.on("/", handleRoot);
  streamServer.on("/stream", handleStream);
  streamServer.begin();

  ws.onEvent(onWS);
  controlServer.addHandler(&ws);
  controlServer.begin();
  
  Serial.println("Tudo pronto!");
  Serial.println("http://192.168.1.90");
}

// ================= LOOP =================
void loop() {
  streamServer.handleClient();
}