#include <PS4Controller.h>
#include <WiFi.h>
#include <micro_ros_arduino.h>
#include <rcl/rcl.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <geometry_msgs/msg/twist.h>
#include <std_msgs/msg/int32.h>

// --- TB6612 #1 ---
#define PWMA_IZQ  25
#define AIN1      26
#define AIN2      27
#define PWMB_SOL  14
#define BIN1_SOL  12
#define BIN2_SOL  13
#define STBY1     33

// --- TB6612 #2 ---
#define PWMA_DER  15
#define AIN1_DER  2
#define AIN2_DER  4
#define STBY2     5

// --- ULTRASONIDO ---
#define TRIG    21
#define ECHO    22
#define UMBRAL  40

// --- WiFi CAM ---
const char* SSID     = "Familia Lasso MO";
const char* PASSWORD = "25280496";
const int   CAM_PORT = 4211;

#define freq 2000

#define MODO_TELE  1
#define MODO_SUMO  2
#define MODO_RATS  3

#define CH_IZQ_PWM  0
#define CH_DER_PWM  1
#define CH_SOL_PWM  2

int modo_actual = MODO_TELE;
bool sumo_activo = false;
unsigned long sumo_start = 0;
bool linterna_on = false;
bool wifi_conectado = false;

int vel_actual = 0;
#define ACELERACION  25
#define VEL_MAX      200
#define VEL_ARRANQUE 80

int Rpwm = 0, Lpwm = 0;
int speed_rc    = 254;
int speed_rc2   = 120;
int minspeed_rc = 30;

float correccion_der = 1.0;
float correccion_izq = 1.0;

bool options_prev   = false;
bool cruz_prev      = false;
bool circulo_prev   = false;
bool cuadrado_prev  = false;
bool triangulo_prev = false;

// --- micro-ROS ---
rcl_publisher_t pub_modo;
rcl_publisher_t pub_distancia;
rcl_publisher_t pub_cmd_vel_raw;
rcl_subscription_t sub_cmd_vel;
std_msgs__msg__Int32 msg_modo;
std_msgs__msg__Int32 msg_distancia;
geometry_msgs__msg__Twist msg_cmd_vel_raw;
geometry_msgs__msg__Twist msg_cmd_vel;
rclc_executor_t executor;
rclc_support_t support;
rcl_allocator_t allocator;
rcl_node_t node;
bool microros_ok = false;

WiFiUDP udp;

/*-------- ULTRASONIDO --------*/
long leerDistancia() {
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  long duracion = pulseIn(ECHO, HIGH, 30000);
  if (duracion == 0) return 9999;
  return duracion * 0.034 / 2;
}

/*-------- SOLENOIDE --------*/
void solenoideOn() {
  ledcWrite(CH_SOL_PWM, 255);
  digitalWrite(BIN1_SOL, HIGH);
  digitalWrite(BIN2_SOL, LOW);
  Serial.println("SOLENOIDE ON");
}

void solenoideOff() {
  ledcWrite(CH_SOL_PWM, 0);
  digitalWrite(BIN1_SOL, LOW);
  digitalWrite(BIN2_SOL, LOW);
  Serial.println("SOLENOIDE OFF");
}

/*-------- MOTORES --------*/
void forward(byte PWM1, byte PWM2, int T) {
  ledcWrite(CH_DER_PWM, PWM1 * correccion_der);
  ledcWrite(CH_IZQ_PWM, PWM2 * correccion_izq);
  digitalWrite(AIN1_DER, HIGH); digitalWrite(AIN2_DER, LOW);
  digitalWrite(AIN1,     LOW);  digitalWrite(AIN2,     HIGH);
  delay(T);
}

void backward(byte PWM1, byte PWM2, int T) {
  ledcWrite(CH_DER_PWM, PWM1 * correccion_der);
  ledcWrite(CH_IZQ_PWM, PWM2 * correccion_izq);
  digitalWrite(AIN1_DER, LOW);  digitalWrite(AIN2_DER, HIGH);
  digitalWrite(AIN1,     HIGH); digitalWrite(AIN2,     LOW);
  delay(T);
}

void giroD(byte PWM1, byte PWM2, int T) {
  ledcWrite(CH_DER_PWM, PWM1 * correccion_der);
  ledcWrite(CH_IZQ_PWM, PWM2 * correccion_izq);
  digitalWrite(AIN1_DER, HIGH); digitalWrite(AIN2_DER, LOW);
  digitalWrite(AIN1,     HIGH); digitalWrite(AIN2,     LOW);
  delay(T);
}

void giroI(byte PWM1, byte PWM2, int T) {
  ledcWrite(CH_DER_PWM, PWM1 * correccion_der);
  ledcWrite(CH_IZQ_PWM, PWM2 * correccion_izq);
  digitalWrite(AIN1_DER, LOW);  digitalWrite(AIN2_DER, HIGH);
  digitalWrite(AIN1,     LOW);  digitalWrite(AIN2,     HIGH);
  delay(T);
}

void mstop(int T) {
  ledcWrite(CH_DER_PWM, 0);
  ledcWrite(CH_IZQ_PWM, 0);
  digitalWrite(AIN1_DER, LOW); digitalWrite(AIN2_DER, LOW);
  digitalWrite(AIN1,     LOW); digitalWrite(AIN2,     LOW);
  delay(T);
}

/*-------- WiFi CAM --------*/
void conectarWiFi() {
  Serial.print("Conectando WiFi");
  WiFi.begin(SSID, PASSWORD);
  int intentos = 0;
  while (WiFi.status() != WL_CONNECTED && intentos < 20) {
    delay(500);
    Serial.print(".");
    intentos++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    wifi_conectado = true;
    udp.begin(CAM_PORT);
    Serial.println("\nWiFi OK - IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("\nWiFi no conectó");
  }
}

void enviarCAM(String cmd) {
  if (!wifi_conectado) return;
  udp.beginPacket(WiFi.broadcastIP(), CAM_PORT);
  udp.print(cmd);
  udp.endPacket();
}

void recibirCAM() {
  if (!wifi_conectado) return;
  int size = udp.parsePacket();
  if (size) {
    char buf[64];
    udp.read(buf, sizeof(buf) - 1);
    buf[size] = 0;
    Serial.println("CAM: " + String(buf));
  }
}

/*-------- CMD_VEL_RAW --------*/
void publicarCmdVel() {
  if (!microros_ok) return;
  if (modo_actual != MODO_RATS) return;

  float lx = 0.0;
  float az = 0.0;

  if (PS4.LStickY() >= 10) {
    lx = map(PS4.LStickY(), 11, 127, 0, 100) / 100.0;
  } else if (PS4.LStickY() <= -10) {
    lx = -map(-PS4.LStickY(), 11, 128, 0, 100) / 100.0;
  }

  if (PS4.RStickX() >= 10) {
    az = -map(PS4.RStickX(), 11, 127, 0, 100) / 100.0;
  } else if (PS4.RStickX() <= -10) {
    az = map(-PS4.RStickX(), 11, 128, 0, 100) / 100.0;
  }

  msg_cmd_vel_raw.linear.x  = lx;
  msg_cmd_vel_raw.angular.z = az;
  rcl_publish(&pub_cmd_vel_raw, &msg_cmd_vel_raw, NULL);
}

/*-------- micro-ROS --------*/
void cmd_vel_callback(const void* msg_in) {
  const geometry_msgs__msg__Twist* msg = (const geometry_msgs__msg__Twist*)msg_in;
  float lx = msg->linear.x;
  float az = msg->angular.z;
  if (modo_actual == MODO_TELE || modo_actual == MODO_RATS) {
    int pwm_izq = constrain((lx - az) * 128, -255, 255);
    int pwm_der = constrain((lx + az) * 128, -255, 255);
    if (pwm_izq > 0) { ledcWrite(CH_IZQ_PWM, pwm_izq); digitalWrite(AIN1, LOW); digitalWrite(AIN2, HIGH); }
    else             { ledcWrite(CH_IZQ_PWM, -pwm_izq); digitalWrite(AIN1, HIGH); digitalWrite(AIN2, LOW); }
    if (pwm_der > 0) { ledcWrite(CH_DER_PWM, pwm_der); digitalWrite(AIN1_DER, HIGH); digitalWrite(AIN2_DER, LOW); }
    else             { ledcWrite(CH_DER_PWM, -pwm_der); digitalWrite(AIN1_DER, LOW); digitalWrite(AIN2_DER, HIGH); }
  }
}

void iniciarMicroROS() {
  set_microros_wifi_transports("Familia Lasso MO", "25280496", "192.168.8.114", 8888);
  allocator = rcl_get_default_allocator();
  if (rclc_support_init(&support, 0, NULL, &allocator) != RCL_RET_OK) return;
  if (rclc_node_init_default(&node, "mini_sumo", "", &support) != RCL_RET_OK) return;

  rclc_publisher_init_default(&pub_modo, &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32), "robot_modo");
  rclc_publisher_init_default(&pub_distancia, &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32), "robot_distancia");
  rclc_publisher_init_default(&pub_cmd_vel_raw, &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(geometry_msgs, msg, Twist), "cmd_vel_raw");
  rclc_subscription_init_default(&sub_cmd_vel, &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(geometry_msgs, msg, Twist), "cmd_vel");

  rclc_executor_init(&executor, &support.context, 1, &allocator);
  rclc_executor_add_subscription(&executor, &sub_cmd_vel, &msg_cmd_vel, &cmd_vel_callback, ON_NEW_DATA);

  microros_ok = true;
  Serial.println("micro-ROS OK");
}

void publicarEstado() {
  if (!microros_ok) return;
  msg_modo.data = modo_actual;
  rcl_publish(&pub_modo, &msg_modo, NULL);
  long dist = leerDistancia();
  msg_distancia.data = (int32_t)dist;
  rcl_publish(&pub_distancia, &msg_distancia, NULL);
}

/*-------- SUMO --------*/
void modoSumo() {
  if (!sumo_activo) return;

  unsigned long now = millis();
  if (now - sumo_start < 5000) {
    mstop(1);
    return;
  }

  long dist = leerDistancia();
  bool enemigo = dist < UMBRAL && dist > 0;

  if (enemigo) {
    if (vel_actual < VEL_ARRANQUE) vel_actual = VEL_ARRANQUE;
    if (vel_actual < VEL_MAX) vel_actual += ACELERACION;
    if (vel_actual > VEL_MAX) vel_actual = VEL_MAX;
    forward(vel_actual, vel_actual, 1);
    Serial.print("ATACANDO vel:"); Serial.println(vel_actual);
  } else {
    if (vel_actual > 0) vel_actual -= ACELERACION;
    if (vel_actual < 0) vel_actual = 0;
    giroD(70, 70, 40);
    Serial.println("BUSCANDO");
  }
}

/*-------- RATS --------*/
void modoRats() {
  if (PS4.Up())    forward(100, 100, 5);
  if (PS4.Down())  backward(100, 100, 5);
  if (PS4.Right()) giroD(100, 100, 5);
  if (PS4.Left())  giroI(100, 100, 5);

  if (PS4.LStickY() >= 10) {
    Lpwm = map(PS4.LStickY(), 11, 127, minspeed_rc, speed_rc);
    Rpwm = map(PS4.LStickY(), 11, 127, minspeed_rc, speed_rc);
    forward(Rpwm, Lpwm, 0);
  } else if (PS4.LStickY() <= -10) {
    Lpwm = map(PS4.LStickY(), -11, -128, minspeed_rc, speed_rc);
    Rpwm = map(PS4.LStickY(), -11, -128, minspeed_rc, speed_rc);
    backward(Rpwm, Lpwm, 0);
  } else if (PS4.RStickX() >= 10) {
    Lpwm = map(PS4.RStickX(), 11, 127, minspeed_rc, speed_rc2);
    Rpwm = map(PS4.RStickX(), 11, 127, minspeed_rc, speed_rc2);
    giroD(Rpwm, Lpwm, 0);
  } else if (PS4.RStickX() <= -10) {
    Lpwm = map(PS4.RStickX(), -11, -128, minspeed_rc, speed_rc2);
    Rpwm = map(PS4.RStickX(), -11, -128, minspeed_rc, speed_rc2);
    giroI(Rpwm, Lpwm, 0);
  } else {
    mstop(0);
  }

  bool triangulo_now = PS4.Triangle();
  if (triangulo_now && !triangulo_prev) {
    linterna_on = !linterna_on;
    if (linterna_on) {
      enviarCAM("FLASH_ON");
      Serial.println("Linterna ON");
    } else {
      enviarCAM("FLASH_OFF");
      Serial.println("Linterna OFF");
    }
  }
  triangulo_prev = triangulo_now;
  recibirCAM();
  publicarCmdVel();
}

/*-------- CALLBACKS --------*/
void onConnect() {
  PS4.setLed(0, 0, 255);
  PS4.sendToController();
  Serial.println("PS4 conectado - MODO: TELEOPERADO");
}

void onDisConnect() {
  sumo_activo = false;
  vel_actual  = 0;
  linterna_on = false;
  enviarCAM("FLASH_OFF");
  solenoideOff();
  mstop(1);
  Serial.println("PS4 desconectado");
}

/*-------- SETUP --------*/
void setup() {
  Serial.begin(115200);

  ledcSetup(CH_IZQ_PWM, freq, 8); ledcAttachPin(PWMA_IZQ, CH_IZQ_PWM);
  ledcSetup(CH_DER_PWM, freq, 8); ledcAttachPin(PWMA_DER, CH_DER_PWM);
  ledcSetup(CH_SOL_PWM, freq, 8); ledcAttachPin(PWMB_SOL, CH_SOL_PWM);

  pinMode(AIN1,     OUTPUT); pinMode(AIN2,     OUTPUT);
  pinMode(BIN1_SOL, OUTPUT); pinMode(BIN2_SOL, OUTPUT);
  pinMode(STBY1,    OUTPUT); digitalWrite(STBY1, HIGH);

  pinMode(AIN1_DER, OUTPUT); pinMode(AIN2_DER, OUTPUT);
  pinMode(STBY2,    OUTPUT); digitalWrite(STBY2, HIGH);

  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);

  solenoideOff();
  mstop(1);

  conectarWiFi();
  iniciarMicroROS();

  PS4.attachOnConnect(onConnect);
  PS4.attachOnDisconnect(onDisConnect);
  PS4.begin();

  Serial.println("Esperando PS4...");
  Serial.println("OPTIONS → modo (azul=TELE | rojo=SUMO | verde=RATS)");
  Serial.println("X       → iniciar sumo (5s)");
  Serial.println("O       → parar sumo");
  Serial.println("□       → solenoide");
  Serial.println("△ RATS  → linterna");
}

/*-------- LOOP --------*/
void loop() {
  if (microros_ok) {
    rclc_executor_spin_some(&executor, RCL_MS_TO_NS(10));
  }

  static unsigned long last_pub = 0;
  if (millis() - last_pub > 500) {
    last_pub = millis();
    publicarEstado();
  }

  bool options_now = PS4.Options();
  if (options_now && !options_prev) {
    sumo_activo = false;
    vel_actual = 0;
    linterna_on = false;
    enviarCAM("FLASH_OFF");
    solenoideOff();
    mstop(1);
    if (modo_actual == MODO_TELE) {
      modo_actual = MODO_SUMO;
      PS4.setLed(255, 0, 0);
      Serial.println("MODO: SUMO");
    } else if (modo_actual == MODO_SUMO) {
      modo_actual = MODO_RATS;
      PS4.setLed(0, 255, 0);
      Serial.println("MODO: RATS");
    } else {
      modo_actual = MODO_TELE;
      PS4.setLed(0, 0, 255);
      Serial.println("MODO: TELEOPERADO");
    }
    PS4.sendToController();
  }
  options_prev = options_now;

  bool cruz_now = PS4.Cross();
  if (cruz_now && !cruz_prev && modo_actual == MODO_SUMO) {
    sumo_activo = true;
    vel_actual  = 0;
    sumo_start  = millis();
    Serial.println("Sumo iniciado 5s...");
  }
  cruz_prev = cruz_now;

  bool circulo_now = PS4.Circle();
  if (circulo_now && !circulo_prev && modo_actual == MODO_SUMO) {
    sumo_activo = false;
    vel_actual = 0;
    mstop(1);
    Serial.println("Sumo detenido");
  }
  circulo_prev = circulo_now;

  bool cuadrado_now = PS4.Square();
  if (cuadrado_now && !cuadrado_prev) {
    solenoideOn();
    delay(300);
    solenoideOff();
  }
  cuadrado_prev = cuadrado_now;

  if (modo_actual == MODO_TELE) {
    if (PS4.Up())    forward(100, 100, 5);
    if (PS4.Down())  backward(100, 100, 5);
    if (PS4.Right()) giroD(100, 100, 5);
    if (PS4.Left())  giroI(100, 100, 5);

    if (PS4.LStickY() >= 10) {
      Lpwm = map(PS4.LStickY(), 11, 127, minspeed_rc, speed_rc);
      Rpwm = map(PS4.LStickY(), 11, 127, minspeed_rc, speed_rc);
      forward(Rpwm, Lpwm, 2);
    } else if (PS4.LStickY() <= -10) {
      Lpwm = map(PS4.LStickY(), -11, -128, minspeed_rc, speed_rc);
      Rpwm = map(PS4.LStickY(), -11, -128, minspeed_rc, speed_rc);
      backward(Rpwm, Lpwm, 2);
    } else if (PS4.RStickX() >= 10) {
      Lpwm = map(PS4.RStickX(), 11, 127, minspeed_rc, speed_rc2);
      Rpwm = map(PS4.RStickX(), 11, 127, minspeed_rc, speed_rc2);
      giroD(Rpwm, Lpwm, 2);
    } else if (PS4.RStickX() <= -10) {
      Lpwm = map(PS4.RStickX(), -11, -128, minspeed_rc, speed_rc2);
      Rpwm = map(PS4.RStickX(), -11, -128, minspeed_rc, speed_rc2);
      giroI(Rpwm, Lpwm, 2);
    } else {
      mstop(1);
    }

  } else if (modo_actual == MODO_SUMO) {
    modoSumo();

  } else if (modo_actual == MODO_RATS) {
    modoRats();
  }

  delay(5);
}