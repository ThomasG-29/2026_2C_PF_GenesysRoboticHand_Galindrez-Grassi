// =====================================================
// TRANSMISOR - ESP32-C3 MINI (guante, COM5)
// Lee los 8 sensores flex y los 10 potenciometros de los dedos
// (2 multiplexores -> ADS1115), calcula la resistencia de cada flex y
// manda todo por ESP-NOW al receptor (mano robot).
//
// Conexionado igual que Conexionado_guante-v3:
//   Flex 1           -> multiplexor 1, canal 0      -> A0 del ADS1115
//                       (antes en mux2 C0; se movio al mux1 cuando se cambiaron los dos mux)
//   Flex 2, 3, 5-7   -> multiplexor 1, canales 1, 2, 4-6 -> A0 del ADS1115
//   Flex 4           -> multiplexor 1, canal 13     -> A0 (el C3 tira la senal a GND)
//   Flex 8           -> multiplexor 1, canal 12     -> A0 (costado del pulgar de la muneca)
//   Pot. base (x5)   -> multiplexor 1, canales 7-11 -> A0 (pulgar ... menique)
//   Pot. arriba (x5) -> multiplexor 2, canales 1-5  -> A1 (pulgar ... menique)
//
// El conversor mide de a 16 cuentas (~2 mV): probablemente es un ADS1015
// (12 bits) vendido como ADS1115. Un ADS1115 original mide 16 veces mas fino.
//
// Flex 6, 7 y 8 (muneca): se arrastran entre si por como estan en el guante.
// Aca no se corrige nada, se manda la resistencia tal cual y el receptor
// separa el movimiento hacia adelante del movimiento hacia los costados.
// 2026-12-19: flex 6, 7 y 8 REEMPLAZADOS. Con el guante puesto y la muneca derecha
// marcan R6 ~12900, R7 ~11700, R8 ~11650 ohm (los anteriores ~20-50 kohm); al doblar
// baja la resistencia (~-900 ohm el 6 hacia adelante, ~-450 a -600 los laterales).
// R7 (C12) baja hacia el menique y R8 (C6) hacia el pulgar; hacia adelante bajan los tres.
//
// BATERIA (ver BATERIA mas abajo): divisor de 10k/10k en A2 del ADS1115.
// Por debajo de BATERIA_BAJA avisa a la mano (bateriaBaja = 1 en el paquete):
// la mano va a HOME y no sigue al guante hasta que la bateria se cargue
// (pase de BATERIA_CARGADA). El bloqueo queda guardado: apagar y prender
// el guante no lo saca, solo cargarlo.
// Comando por el monitor serie: b 3.95 = corregir la medicion con lo que
// marca el tester en la bateria (se guarda en la memoria).
// CARGA: sin cables extra, se deduce si el cargador esta enchufado por como
// cambia la tension (ver CARGA mas abajo) y se manda a la mano (estadoCarga).
//
// BOTONES Y LEDS (ver BOTONES mas abajo):
//   PARADA (con retencion): cada toque (apretarlo o soltarlo) activa o libera la
//          parada: la mano queda quieta donde esta. Es UN solo estado compartido
//          con el boton PARADA de la pagina: lo que se activa en uno se libera
//          desde el otro. LED parpadeando mientras esta activa (el LED manda, no
//          la posicion del boton).
//   HOME   (sin retencion): igual que h en el receptor: la mano va a HOME y se
//          queda ahi hasta volver a apretarlo. LED fijo mientras esta en HOME.
//   CAL    (sin retencion): calibracion completa en la mano (c y despues m: dedos
//          y muneca, ~61 s). Antes de empezar pregunta por el monitor serie:
//          s + Enter = calibrar, n + Enter = cancelar (sin respuesta en
//          CAL_CONFIRMAR_MS se cancela sola). LED: fijo al confirmar; durante la calibracion
//          muestra que hacer en cada fase (lo avisa la mano con PaqueteMano):
//            lento          = mano abierta, muneca derecha, quieta
//            rapido         = hacer el movimiento que sigue (cerrar la mano;
//                             muneca adelante / al menique / al pulgar)
//            doble destello = abrir y separar los dedos
//          Al terminar queda fijo 2 s y se apaga.
//          La pregunta s/n tambien se puede contestar desde la pagina web.
//
// PAGINA WEB (ver PAGINA WEB mas abajo):
//   El guante crea su propia red WiFi (AP_NOMBRE, clave AP_CLAVE) en el mismo
//   canal que ESP-NOW. Desde la notebook: conectarse a esa red y abrir
//   http://192.168.4.1 -> bateria, carga, comunicacion con la mano, parada,
//   HOME, sensores, mensajes del monitor y comandos (b, s/n).
//   Botones PARADA, HOME y CAL en la pagina: hacen lo mismo que los del guante
//   (cada uno comparte el estado con el del guante: se activa en uno y se
//   libera en el otro).
//   Con "5. Mano - ESP32(Receptor)" ademas: tension de los servos, que esta
//   haciendo la mano, paquetes perdidos, sus mensajes ("MANO: ...") y la
//   CALIBRACION GUIADA: al calibrar (boton CAL del guante o de la pagina) la
//   pagina muestra cada paso (que hacer con la mano y la muneca) y cuanto falta.
// =====================================================
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Wire.h>
#include <Adafruit_ADS1X15.h>
#include <Preferences.h>
#include <WebServer.h>
#include "paquete.h"
#include "pagina.h"

// =====================================================
// CONSOLA: todo lo que se imprime sale por el monitor serie (igual que antes)
// y ademas se guarda para la pagina web. Las lineas del historial ("ENVIADO
// ...") no se guardan: en la pagina se ven como valores en vivo.
// =====================================================
#define CONSOLA_LINEAS 40     // lineas que recuerda para la pagina
#define CONSOLA_LARGO  210    // caracteres por linea (lo que sobra se corta; "MANO: " + TEXTO_LARGO)

class Consola : public Print {
public:
  uint32_t total = 0;   // lineas guardadas desde que arranco (numera cada linea)
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t *buf, size_t n) override {
    Serial.write(buf, n);
    for (size_t i = 0; i < n; i++) guardar(buf[i]);
    return n;
  }
  // Linea numero k (sirve para las ultimas CONSOLA_LINEAS)
  const char *linea(uint32_t k) { return lineas[k % CONSOLA_LINEAS]; }
private:
  char lineas[CONSOLA_LINEAS][CONSOLA_LARGO];
  char actual[CONSOLA_LARGO];
  uint8_t largo = 0;
  void guardar(char c) {
    if (c == '\r') return;
    if (c != '\n') {
      if (largo < CONSOLA_LARGO - 1) actual[largo++] = c;
      return;
    }
    actual[largo] = 0;
    if (largo && strncmp(actual, "ENVIADO", 7) != 0) {
      memcpy(lineas[total % CONSOLA_LINEAS], actual, largo + 1);
      total++;
    }
    largo = 0;
  }
};
Consola consola;

// MAC del receptor (ESP32, COM3)
uint8_t macReceptor[] = {0x20, 0x9B, 0xA9, 0x69, 0x0C, 0x00};

// El C3 mini falla con la potencia por defecto (19.5 dBm):
// con 8.5 dBm los envios llegan al 100%.
#define POTENCIA_TX WIFI_POWER_8_5dBm

#define PERIODO_ENVIO_MS 40   // 25 paquetes por segundo

// Red WiFi propia del guante para la pagina web (ver PAGINA WEB).
// La clave tiene que tener 8 caracteres o mas (si no, la red no se crea).
// Con la red prendida la radio transmite todo el tiempo: la bateria dura menos.
#define AP_NOMBRE       "Genesys-RoboticHand"
#define AP_CLAVE        "genesys2026"
#define AP_MAX_CLIENTES 2

// =====================================================
// HARDWARE (igual que Conexionado_guante-v3)
// =====================================================
#define SDA_PIN 8
#define SCL_PIN 9

#define MUX_S0 10
#define MUX_S1 2
#define MUX_S2 3
#define MUX_S3 4
// S0-S3 se comparten entre los dos multiplexores:
// seleccionan el mismo canal en los dos al mismo tiempo.

#define ADS_CANAL_MUX1 0   // SIG del multiplexor 1 -> A0 del ADS1115
#define ADS_CANAL_MUX2 1   // SIG del multiplexor 2 -> A1 del ADS1115

// Donde esta cada flex: canal del multiplexor y entrada del ADS1115
typedef struct {
  uint8_t canalMux;
  uint8_t entradaAds;
} SensorFlex;

const SensorFlex FLEX[CANT_FLEX] = {
  {0, ADS_CANAL_MUX1},   // Flex 1
  {1, ADS_CANAL_MUX1},   // Flex 2
  {2, ADS_CANAL_MUX1},   // Flex 3
  {13, ADS_CANAL_MUX1},  // Flex 4 (el C3 de este mux tira la senal a GND)
  {4, ADS_CANAL_MUX1},   // Flex 5
  {5, ADS_CANAL_MUX1},   // Flex 6
  // Flex 7 y 8: en la carcasa quedaron montados al reves (2026-12-05), asi que se
  // intercambian aca sus canales del mux (antes Flex 7 = C6 y Flex 8 = C12)
  {12, ADS_CANAL_MUX1},  // Flex 7 (costado del menique de la muneca)
  {6, ADS_CANAL_MUX1},   // Flex 8 (costado del pulgar de la muneca)
};

// =====================================================
// POTENCIOMETROS DEL MECANISMO DE CADA DEDO (Mecanismo de sensorizacion.iam)
// Dos por dedo, en el orden de pot[] del paquete:
//   base (apertura lateral) -> multiplexor 1, C7 pulgar ... C11 menique
//   arriba (flexion nudillo) -> multiplexor 2, C1 pulgar ... C5 menique
// (verificado moviendo cada dedo el 2026-10-24; M2 C6 no se usa)
// =====================================================
const SensorFlex POT[CANT_POT] = {
  {7,  ADS_CANAL_MUX1},   // base pulgar
  {8,  ADS_CANAL_MUX1},   // base indice
  {9,  ADS_CANAL_MUX1},   // base medio
  {10, ADS_CANAL_MUX1},   // base anular
  {11, ADS_CANAL_MUX1},   // base menique
  {1,  ADS_CANAL_MUX2},   // arriba pulgar
  {2,  ADS_CANAL_MUX2},   // arriba indice
  {3,  ADS_CANAL_MUX2},   // arriba medio
  {4,  ADS_CANAL_MUX2},   // arriba anular
  {5,  ADS_CANAL_MUX2},   // arriba menique
};
const char *NOMBRE_POT[CANT_POT] = {"Bpul", "Bind", "Bmed", "Banu", "Bmen",
                                    "Apul", "Aind", "Amed", "Aanu", "Amen"};

Adafruit_ADS1115 ads;

// =====================================================
// DIVISOR DE TENSION DEL FLEX
// La resistencia fija va entre VCC y la salida y el flex entre la salida
// y GND (Conexionados/Circuito_guante - v2_bb): V = VCC * R / (R_FIJA + R).
// Como estan montados en el guante, al doblarlo BAJA su resistencia y la lectura.
// =====================================================
#define VCC_DIVISOR 3.3f       // alimentacion del divisor (V)
#define R_FIJA      10000.0f   // resistencia fija del divisor (ohms)

// Lecturas por sensor en cada envio (la mediana descarta picos).
// 8 flex x 3 lecturas + 10 potenciometros x 1 = ~31 ms (entra en los 40 ms).
#define MUESTRAS_MEDIANA 3

// =====================================================
// BATERIA (LiPo 3.7 V 1000 mAh, Conexionados/Circuito_guante - v2_bb)
// B+ -> 10k -> A2 del ADS1115 -> 10k -> GND: A2 = bateria / 2
// (bateria llena 4.2 V -> 2.1 V en A2, dentro del rango del ADS a 3.3 V)
// =====================================================
#define ADS_CANAL_BATERIA     2
#define DIVISOR_BATERIA       ((10000.0f + 10000.0f) / 10000.0f)
#define BATERIA_AVISO         3.60f   // V: solo avisa por el monitor (queda poca carga)
#define BATERIA_BAJA          3.40f   // V: la mano va a HOME y se bloquea hasta cargar
                                      //    (queda ~5-10 % de carga: margen para que el guante siga
                                      //    mandando paquetes y la mano se quede en HOME)
#define BATERIA_CARGADA       3.90f   // V: se desbloquea (hace falta enchufar el cargador:
                                      //    la bateria sola no vuelve a subir tanto)
#define BATERIA_SIN_MEDICION  2.50f   // V: por debajo, el divisor no esta conectado
                                      //    (una LiPo nunca llega tan abajo: el TP4056 la corta)
#define TIEMPO_BATERIA_MS     5000    // tiene que estar baja (o cargada) este tiempo seguido
#define PERIODO_BATERIA_MS    200     // cada cuanto se mide (una lectura del ADS, ~1.2 ms)
// La tension tiene un ripple real de unos +-20-30 mV: la radio (WiFi de la pagina + ESP-NOW
// cada 40 ms) consume a rafagas y la bateria baja unos mV en cada una. Por eso:
//   - mediana de las ultimas MEDIANA_BATERIA lecturas: descarta las que caen en una rafaga
//   - "bateria": filtro de ~1 s -> proteccion (bloqueo / desbloqueo) y deteccion de carga
//   - "bateriaMostrada": filtro de ~TAU_BATERIA_MOSTRADA_S -> lo que se ve (pagina, mano,
//     historial). En la zona media de la LiPo 10 mV son ~4 % en la pagina: sin este filtro
//     el porcentaje saltaba 10-15 puntos.
#define MEDIANA_BATERIA        5
#define TAU_BATERIA_MOSTRADA_S 20.0f
#define SALTO_BATERIA_MOSTRADA 0.15f  // V: una diferencia mayor es un cambio real (divisor
                                      //    reconectado...): lo mostrado salta sin esperar

Preferences memoria;
float bateria = 0;              // tension de la bateria (V, filtrada ~1 s: proteccion y carga)
float bateriaMostrada = 0;      // tension de la bateria (V, filtrada ~20 s: para mostrar)
float factorBateria = 1.0f;     // correccion por la tolerancia de las resistencias (comando b)
bool bateriaBaja = false;       // bloqueo: se guarda en la memoria hasta que se carga
bool avisoBateria = false;

// =====================================================
// CARGA (deducida de la tension, sin conectar nada mas)
// Al enchufar el cargador la tension pega un salto para arriba (la corriente
// de carga por la resistencia interna de la bateria); al desenchufarlo, el salto
// es para abajo. Se compara el promedio de los ultimos 3 s con el de hace 10 s.
// (Una subida LENTA no sirve: la lectura oscila +-15 mV por el consumo a rafagas
// del WiFi y la bateria se recupera sola unos mV cuando baja el consumo; con eso
// el 2026-11-08 marcaba "cargando" sin cargador. Cargando de verdad sube solo
// ~10-15 mV por minuto.)
// Limitaciones: con la bateria casi llena la tension casi no cambia, y si el
// cargador ya estaba enchufado al prender el guante no hay salto que ver
// (enchufarlo con el guante ya prendido).
// =====================================================
#define CARGA_SALTO_V          0.06f  // V: salto (enchufar / desenchufar). Ruido medido: +-0.017
#define CARGA_PROMEDIO_S       3      // s: muestras que se promedian de cada lado
#define CARGA_SEPARACION_S     10     // s: entre el promedio de ahora y el de antes
#define BATERIA_LLENA          4.15f  // V: cargando y por encima de esto = llena (o casi)
#define BATERIA_LLENA_SALIDA   4.08f  // V: estando llena, por debajo = cargador desenchufado
#define CARGA_HISTORIAL_S      (CARGA_SEPARACION_S + CARGA_PROMEDIO_S)
#define CARGA_ESPERA_INICIO_MS 15000  // al encender la lectura sube ~0.08 V en 5 s (arranque del
                                      // WiFi): recien despues de esto se empieza a mirar
#define CARGA_ESPERA_USB_MS    60000  // al conectar/desconectar la PC con el boton prendido la C3
                                      // toma parte de la energia del USB, la bateria queda con menos
                                      // consumo y su tension sube como si cargara (de golpe y despues
                                      // despacio ~1 min): se espera a que se estabilice

uint8_t estadoCarga = CARGA_NO;
float historialBateria[CARGA_HISTORIAL_S];   // una muestra por segundo
int histPos = 0, histCant = 0;
float ultimoSalto = 0;          // ultimo salto medido (se ve con el comando b)
uint32_t tCambioUsb = 0;        // cuando se conecto/desconecto la PC (0 = nunca)

// =====================================================
// BOTONES Y LEDS
// Cada boton va entre su GPIO y GND (usa el pull-up interno, sin resistencia).
// Cada LED: GPIO -> resistencia (220-330 ohm) -> LED -> GND.
// Si se cablea distinto, cambiar BOTON_APRETADO / LED_ENCENDIDO.
// GPIO 20 y 21 son el RX/TX de la UART0: como el monitor serie va por el USB
// nativo no molestan (solo no apretar CAL mientras la placa arranca).
// =====================================================
#define PIN_LED_PARADA    0
#define PIN_BOTON_PARADA  5
#define PIN_LED_HOME      6
#define PIN_BOTON_HOME    7
#define PIN_LED_CAL       20
#define PIN_BOTON_CAL     21

#define BOTON_APRETADO    LOW    // boton a GND con pull-up interno
#define LED_ENCENDIDO     HIGH

#define ANTIRREBOTE_MS        30     // el boton tiene que quedar quieto este tiempo
#define PARPADEO_PARADA_MS    200    // LED de parada: 200 ms prendido / 200 ms apagado
// LED de calibracion durante la calibracion (el patron lo decide la mano segun la fase):
#define CAL_LENTO_MS          600    // lento: 600 ms prendido / 600 apagado (mano abierta, quieta)
#define CAL_RAPIDO_MS         120    // rapido: 120 / 120 (hacer el movimiento que sigue)
#define CAL_DESTELLO_MS       120    // doble destello: 2 x (120 prendido / 120 apagado) y pausa
#define CAL_DOBLE_PERIODO_MS  1100   //   (separar los dedos)
#define CAL_LED_FINAL_MS      2000   // LED fijo al terminar la calibracion
#define CAL_ESPERA_MANO_MS    1500   // si la mano no empieza a calibrar en este tiempo, se apaga el LED
#define CAL_CONFIRMAR_MS      15000  // tiempo para responder s/n en el monitor al apretar CAL
#define ESTADO_MANO_TIMEOUT_MS 1000  // sin paquetes de la mano este tiempo = sin respuesta

typedef struct {
  uint8_t  pin;
  bool     estable;    // estado ya filtrado (true = apretado)
  bool     leido;      // ultima lectura
  uint32_t tCambio;    // cuando cambio la lectura
} Boton;

Boton botonParada = {PIN_BOTON_PARADA}, botonHome = {PIN_BOTON_HOME}, botonCal = {PIN_BOTON_CAL};

bool paradaEmergencia = false;  // boton del guante apretado O parada de la pagina
uint32_t tParada = 0;            // cuando se activo la parada (para el parpadeo)
bool homeGuante = false;
uint8_t pedidosCal = 0;
bool calPorConfirmar = false;    // se apreto CAL y se espera s/n en el monitor
uint32_t tCalPorConfirmar = 0;

// LED de calibracion
enum { LEDCAL_APAGADO, LEDCAL_ESPERANDO, LEDCAL_CALIBRANDO, LEDCAL_TERMINADO } ledCal = LEDCAL_APAGADO;
uint32_t tLedCal = 0;

// Lo que avisa la mano (PaqueteMano)
volatile bool manoCalibrando = false;
volatile uint8_t manoPatron = LED_CAL_NO;   // patron del LED segun la fase de la calibracion
volatile uint32_t tEstadoMano = 0;          // cuando llego el ultimo (0 = nunca)

// Lo que avisa la mano para la pagina (PaqueteManoEstado). Una mano con el programa
// anterior a la pagina web no lo manda: en la pagina queda "sin dato".
volatile uint16_t manoTension_mV = 0;
volatile uint8_t manoEstadoTension = TENSION_SIN_MEDIR;
volatile uint8_t manoModo = MODO_HOME;
volatile uint32_t manoRecibidos = 0, manoPerdidos = 0;
volatile uint32_t tInfoMano = 0;            // cuando llego el ultimo (0 = nunca)
volatile uint8_t calPasoMano = 0, calPasosMano = 0, calIndicacionMano = 0;   // paso de la calibracion
volatile uint16_t calRestanteMano_ds = 0, calDuracionMano_ds = 0;

// Mensajes de la mano (PaqueteTexto): llegan en la tarea del WiFi y se pasan a
// la consola en loop() (revisarTextosMano)
QueueHandle_t colaTextosMano;
#define TEXTOS_MANO_EN_COLA 12

// =====================================================

volatile uint32_t ackOk = 0, ackFallidos = 0;

// MANO SIN RESPONDER: cada paquete sin ACK se reintenta muchas veces a baja
// velocidad y, mandando cada 40 ms, la radio queda ocupada casi todo el tiempo:
// la red WiFi de la pagina deja de salir y no aparece en la notebook
// (verificado 2026-12-12 con la mano apagada). Por eso, despues de
// MANO_AUSENTE_FALLOS envios seguidos sin ACK (~1 s), se sigue leyendo cada
// 40 ms (la pagina se ve en vivo) pero se manda 1 de cada MANO_AUSENTE_ENVIAR_CADA_N
// (~400 ms). Con el primer ACK vuelve solo a mandar cada 40 ms.
#define MANO_AUSENTE_FALLOS         25
#define MANO_AUSENTE_ENVIAR_CADA_N  10
volatile uint32_t fallosSeguidos = 0;   // envios seguidos sin ACK

#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 3, 0)
void onEnviado(const wifi_tx_info_t *info, esp_now_send_status_t estado) {
#else
void onEnviado(const uint8_t *mac, esp_now_send_status_t estado) {
#endif
  if (estado == ESP_NOW_SEND_SUCCESS) {
    ackOk++;
    fallosSeguidos = 0;
  } else {
    ackFallidos++;
    fallosSeguidos++;
  }
}

// Modo que informa la mano (-1 = sin dato nuevo): se adopta en seguirModoDeLaMano()
volatile int8_t manoModoCamara = -1;

// Paquete de vuelta de la mano: si esta calibrando (para el LED de calibracion)
#if ESP_ARDUINO_VERSION_MAJOR >= 3
void onRecibido(const esp_now_recv_info_t *info, const uint8_t *datos, int largo) {
#else
void onRecibido(const uint8_t *mac, const uint8_t *datos, int largo) {
#endif
  if (largo < 1) return;
  if (datos[0] == TIPO_MANO_ESTADO && largo == sizeof(PaqueteManoEstado)) {
    PaqueteManoEstado e;
    memcpy(&e, datos, sizeof(e));
    manoTension_mV = e.tension_mV;
    manoEstadoTension = e.estadoTension;
    manoModo = e.modo;
    manoRecibidos = e.recibidos;
    manoPerdidos = e.perdidos;
    calPasoMano = e.calPaso;
    calPasosMano = e.calPasos;
    calIndicacionMano = e.calIndicacion;
    calRestanteMano_ds = e.calRestante_ds;
    calDuracionMano_ds = e.calDuracion_ds;
    manoModoCamara = e.modoCamara;
    tInfoMano = millis();
    return;
  }
  if (datos[0] == TIPO_TEXTO && largo > 1 && largo <= (int)sizeof(PaqueteTexto)) {
    char texto[TEXTO_LARGO];
    int n = min(largo - 1, TEXTO_LARGO - 1);
    memcpy(texto, datos + 1, n);
    texto[n] = 0;
    xQueueSend(colaTextosMano, texto, 0);   // cola llena: se pierde esa linea
    return;
  }
  if (largo != sizeof(PaqueteMano) || datos[0] != TIPO_MANO) return;
  const PaqueteMano *m = (const PaqueteMano *)datos;
  manoCalibrando = m->calibrando;
  manoPatron = m->patronLed;
  tEstadoMano = millis();
}

// =====================================================
// BOTONES Y LEDS
// =====================================================
void iniciarBoton(Boton &b) {
  pinMode(b.pin, INPUT_PULLUP);
  delay(2);
  b.estable = b.leido = digitalRead(b.pin) == BOTON_APRETADO;
  b.tCambio = millis();
}

// Antirrebote: devuelve true cuando el estado filtrado cambia
bool leerBoton(Boton &b) {
  bool apretado = digitalRead(b.pin) == BOTON_APRETADO;
  uint32_t ahora = millis();
  if (apretado != b.leido) {
    b.leido = apretado;
    b.tCambio = ahora;
  }
  if (b.leido != b.estable && ahora - b.tCambio >= ANTIRREBOTE_MS) {
    b.estable = b.leido;
    return true;
  }
  return false;
}

// Parada: un solo estado para el boton del guante y el de la pagina. Cada toque
// de cualquiera de los dos la activa o la libera (el boton del guante es con
// retencion: apretarlo y soltarlo cuentan como un toque cada uno).
// quien = "BOTON PARADA" o "PAGINA (PARADA)"
void fijarParada(bool activa, const char *quien) {
  if (activa == paradaEmergencia) return;
  paradaEmergencia = activa;
  tParada = millis();
  if (activa) consola.printf(">>> %s: PARADA DE EMERGENCIA, la mano queda quieta\n", quien);
  else consola.printf(">>> %s: parada liberada, la mano vuelve a seguir al guante\n", quien);
}

// MODO CAMARA (boton de la pagina): la mano deja de seguir a los sensores del
// guante y sigue a la camara (programa de la PC conectado por USB a la mano,
// ver MODO CAMARA en el receptor). El guante sigue mandando paquetes (con modoCamara = 1) para que la
// PARADA y HOME sigan llegando a la mano y la pagina siga viendo su estado.
// No se guarda: al reiniciar el guante arranca en modo guante, pero si la mano estaba en modo
// camara el guante lo adopta (ver seguirModoDeLaMano).
// El modo tambien se puede elegir en la mano (comandos cam / guante de su monitor serie): la mano
// lo informa en PaqueteManoEstado y el guante lo adopta, asi la pagina muestra el modo real.
bool modoCamara = false;
uint32_t tModoPagina = 0;            // cuando se cambio el modo desde la pagina
#define ESPERA_MODO_MANO_MS 2000     // despues de cambiarlo aca, la mano tarda en enterarse: lo que
                                     // informe durante este tiempo puede ser el modo viejo

void fijarModoCamara(bool camara) {
  if (camara == modoCamara) return;
  if (camara && (calPorConfirmar || ledCal == LEDCAL_ESPERANDO || ledCal == LEDCAL_CALIBRANDO)) {
    consola.println(">>> PAGINA (MODO): no se cambia a modo camara durante una calibracion");
    return;
  }
  modoCamara = camara;
  tModoPagina = millis();
  manoModoCamara = -1;   // solo cuenta lo que la mano informe desde ahora
  consola.println(camara ? ">>> MODO CAMARA: la mano deja de seguir al guante y sigue a la camara de la PC"
                         : ">>> MODO GUANTE: la mano vuelve a seguir al guante");
}

// Se llama desde loop(): si la mano informa otro modo (elegido en su monitor), se adopta
void seguirModoDeLaMano() {
  int8_t m = manoModoCamara;
  if (m < 0 || (bool)m == modoCamara) return;
  if (tModoPagina && millis() - tModoPagina < ESPERA_MODO_MANO_MS) return;
  modoCamara = m;
  calPorConfirmar = false;   // en modo camara no se calibra
  consola.println(modoCamara ? ">>> MODO CAMARA (elegido en la mano): la mano sigue a la camara de la PC"
                             : ">>> MODO GUANTE (elegido en la mano): la mano vuelve a seguir al guante");
}

// Home (sin retencion): cada toque cambia de estado. Con la parada activa no
// hace nada (la mano no se puede mover). quien = "BOTON HOME" o "PAGINA (HOME)"
void alternarHome(const char *quien) {
  if (paradaEmergencia) {
    consola.printf(">>> %s: ignorado, hay una PARADA DE EMERGENCIA\n", quien);
    return;
  }
  homeGuante = !homeGuante;
  if (homeGuante) consola.printf(">>> %s: la mano va a HOME y se queda ahi (apretar otra vez para seguir al guante)\n", quien);
  else consola.printf(">>> %s: la mano vuelve a seguir al guante\n", quien);
}

// Calibracion (sin retencion): cada toque pregunta (monitor y pagina) si se
// quiere calibrar; la calibracion guiada arranca recien al responder s
void pedirCalibracion(const char *quien) {
  if (modoCamara) {
    consola.printf(">>> %s: ignorado, en modo camara no se calibra el guante\n", quien);
  } else if (ledCal == LEDCAL_ESPERANDO || ledCal == LEDCAL_CALIBRANDO) {
    consola.printf(">>> %s: ignorado, ya hay una calibracion en curso\n", quien);
  } else if (calPorConfirmar) {
    consola.printf(">>> %s: falta responder: s = calibrar | n = cancelar\n", quien);
  } else {
    calPorConfirmar = true;
    tCalPorConfirmar = millis();
    consola.printf("\n>>> %s: Desea calibrar la mano? (~61 s)\n"
                  ">>>   s + Enter = SI | n + Enter = NO  (se cancela sola en %d s)\n",
                  quien, CAL_CONFIRMAR_MS / 1000);
  }
}

// Se llama muy seguido (tambien entre lectura y lectura de los sensores para
// no perder un toque corto)
void revisarBotones() {
  if (leerBoton(botonParada)) fijarParada(!paradaEmergencia, "BOTON PARADA");
  if (leerBoton(botonHome) && botonHome.estable) alternarHome("BOTON HOME");
  if (leerBoton(botonCal) && botonCal.estable) pedirCalibracion("BOTON CAL");

  // Sin respuesta a tiempo: se cancela
  if (calPorConfirmar && millis() - tCalPorConfirmar >= CAL_CONFIRMAR_MS) {
    calPorConfirmar = false;
    consola.println(">>> BOTON CAL: sin respuesta, calibracion cancelada");
  }
}

// Respuesta a la pregunta del boton CAL (desde leerComandos)
void responderCal(bool si) {
  calPorConfirmar = false;
  if (!si) {
    consola.println(">>> BOTON CAL: calibracion cancelada");
  } else if (modoCamara) {
    consola.println(">>> BOTON CAL: ignorado, en modo camara no se calibra el guante");
  } else if (ledCal == LEDCAL_ESPERANDO || ledCal == LEDCAL_CALIBRANDO) {
    consola.println(">>> BOTON CAL: ignorado, ya hay una calibracion en curso");
  } else {
    pedidosCal++;
    ledCal = LEDCAL_ESPERANDO;
    tLedCal = millis();
    consola.println(">>> BOTON CAL: calibracion pedida a la mano");
  }
}

void escribirLed(uint8_t pin, bool prendido) {
  digitalWrite(pin, prendido ? LED_ENCENDIDO : !LED_ENCENDIDO);
}

// LED de calibracion durante la calibracion: t = tiempo desde que empezo la fase
bool ledPatronCal(uint8_t patron, uint32_t t) {
  switch (patron) {
    case LED_CAL_MOVER:   return (t / CAL_RAPIDO_MS) % 2 == 0;
    case LED_CAL_SEPARAR: { uint32_t f = t % CAL_DOBLE_PERIODO_MS;
                            return f < CAL_DESTELLO_MS || (f >= 2 * CAL_DESTELLO_MS && f < 3 * CAL_DESTELLO_MS); }
    default:              return (t / CAL_LENTO_MS) % 2 == 0;   // LED_CAL_QUIETA
  }
}

void actualizarLeds() {
  uint32_t ahora = millis();

  // Parada: parpadea mientras esta activa (arranca prendido)
  escribirLed(PIN_LED_PARADA, paradaEmergencia && ((ahora - tParada) / PARPADEO_PARADA_MS) % 2 == 0);

  // Home: fijo mientras esta pedido
  escribirLed(PIN_LED_HOME, homeGuante);

  // Calibracion
  bool hayMano = tEstadoMano && ahora - tEstadoMano < ESTADO_MANO_TIMEOUT_MS;
  bool calibrando = hayMano && manoCalibrando;
  // Cada fase nueva arranca el patron desde el principio (prendido)
  static uint8_t patronAntes = LED_CAL_NO;
  static uint32_t tPatron = 0;
  uint8_t patron = manoPatron;
  if (patron != patronAntes) {
    patronAntes = patron;
    tPatron = ahora;
  }
  switch (ledCal) {
    case LEDCAL_APAGADO:
    case LEDCAL_TERMINADO:
      // Tambien parpadea si se calibra con c o m desde el monitor del receptor
      if (calibrando) { ledCal = LEDCAL_CALIBRANDO; tLedCal = ahora; }
      else if (ledCal == LEDCAL_TERMINADO && ahora - tLedCal >= CAL_LED_FINAL_MS) ledCal = LEDCAL_APAGADO;
      break;
    case LEDCAL_ESPERANDO:
      if (calibrando) {
        ledCal = LEDCAL_CALIBRANDO;
        tLedCal = ahora;
      } else if (ahora - tLedCal >= CAL_ESPERA_MANO_MS) {
        ledCal = LEDCAL_APAGADO;
        consola.println(hayMano ? ">>> BOTON CAL: la mano no pudo calibrar (todavia sin datos del guante: ver su monitor)"
                               : ">>> BOTON CAL: la mano no responde (sin comunicacion)");
      }
      break;
    case LEDCAL_CALIBRANDO:
      if (!hayMano) {
        ledCal = LEDCAL_APAGADO;
        consola.println(">>> CALIBRACION: se perdio la comunicacion con la mano");
      } else if (!manoCalibrando) {
        ledCal = LEDCAL_TERMINADO;
        tLedCal = ahora;
        consola.println(">>> CALIBRACION terminada");
      }
      break;
  }
  bool prendido = ledCal == LEDCAL_ESPERANDO || ledCal == LEDCAL_TERMINADO ||
                  (ledCal == LEDCAL_CALIBRANDO && ledPatronCal(patron, ahora - tPatron));
  escribirLed(PIN_LED_CAL, prendido);
}

void selectMuxChannel(uint8_t canal) {
  digitalWrite(MUX_S0, canal & 0x01);
  digitalWrite(MUX_S1, canal & 0x02);
  digitalWrite(MUX_S2, canal & 0x04);
  digitalWrite(MUX_S3, canal & 0x08);
  delayMicroseconds(100);
}

// Mediana de varias lecturas: elimina picos sueltos sin agregar retardo
int16_t leerFlex(const SensorFlex &s) {
  selectMuxChannel(s.canalMux);
  int16_t m[MUESTRAS_MEDIANA];
  for (int i = 0; i < MUESTRAS_MEDIANA; i++) {
    int16_t v = ads.readADC_SingleEnded(s.entradaAds);
    int j = i;
    while (j > 0 && m[j - 1] > v) { m[j] = m[j - 1]; j--; }  // insercion ordenada
    m[j] = v;
  }
  return m[MUESTRAS_MEDIANA / 2];
}

uint32_t calcularResistencia(int16_t adc) {
  float v = ads.computeVolts(adc);
  if (v >= VCC_DIVISOR - 0.001f) return 9999999;   // salida en VCC: flex abierto (sin GND)
  if (v <= 0) return 0;                            // salida en GND: flex en corto
  return (uint32_t)(R_FIJA * v / (VCC_DIVISOR - v));
}

// Un potenciometro es un divisor de baja impedancia: con una lectura alcanza
int16_t leerPot(const SensorFlex &s) {
  selectMuxChannel(s.canalMux);
  return ads.readADC_SingleEnded(s.entradaAds);
}

// =====================================================
// BATERIA
// =====================================================
float leerBateria() {
  return ads.computeVolts(ads.readADC_SingleEnded(ADS_CANAL_BATERIA)) * DIVISOR_BATERIA * factorBateria;
}

bool bateriaMedible() { return bateria >= BATERIA_SIN_MEDICION; }

// Mediana de las ultimas MEDIANA_BATERIA lecturas (con menos lecturas, de las que haya)
float medianaBateria(float v) {
  static float ultimas[MEDIANA_BATERIA];
  static int pos = 0, cant = 0;
  ultimas[pos] = v;
  pos = (pos + 1) % MEDIANA_BATERIA;
  if (cant < MEDIANA_BATERIA) cant++;
  float o[MEDIANA_BATERIA];
  for (int i = 0; i < cant; i++) {   // ordenamiento por insercion (son 5 valores)
    float x = ultimas[i];
    int j = i - 1;
    while (j >= 0 && o[j] > x) { o[j + 1] = o[j]; j--; }
    o[j + 1] = x;
  }
  return o[cant / 2];
}

// Lo que se muestra sigue a "bateria" despacio, salvo un cambio grande (salta) y al
// encender: hasta que arranca el WiFi la tension esta unos 40 mV mas alta y, con el
// filtro lento, lo mostrado tardaba mas de un minuto en acomodarse
void actualizarBateriaMostrada() {
  if (bateriaMostrada == 0 || millis() < CARGA_ESPERA_INICIO_MS ||
      fabsf(bateria - bateriaMostrada) > SALTO_BATERIA_MOSTRADA)
    bateriaMostrada = bateria;
  else
    bateriaMostrada += (PERIODO_BATERIA_MS / 1000.0f / TAU_BATERIA_MOSTRADA_S) * (bateria - bateriaMostrada);
}

void guardarBloqueo(bool baja) {
  bateriaBaja = baja;
  memoria.putBool("batBaja", baja);
}

// Promedio de CARGA_PROMEDIO_S muestras, empezando por la de hace "desde" segundos (0 = la ultima)
float promedioBateria(int desde) {
  float suma = 0;
  for (int s = desde; s < desde + CARGA_PROMEDIO_S; s++)
    suma += historialBateria[(histPos - 1 - s + 2 * CARGA_HISTORIAL_S) % CARGA_HISTORIAL_S];
  return suma / CARGA_PROMEDIO_S;
}

void reiniciarHistorial() { histPos = histCant = 0; }

const char *textoCarga(uint8_t e) {
  return e == CARGA_CARGANDO ? "CARGANDO" : e == CARGA_LLENA ? "LLENA (cargador enchufado)" : "no carga";
}

void cambiarCarga(uint8_t nuevo) {
  if (nuevo == estadoCarga) return;
  estadoCarga = nuevo;
  reiniciarHistorial();   // el salto que se acaba de ver no tiene que volver a contar
  bateriaMostrada = bateria;   // enchufar / desenchufar el cargador se ve enseguida
  consola.printf(">>> CARGA: %s (%.2f V)", textoCarga(nuevo), bateria);
  if (nuevo == CARGA_CARGANDO && bateriaBaja)
    consola.printf(" | la mano se desbloquea al pasar %.2f V", BATERIA_CARGADA);
  if (nuevo == CARGA_NO) consola.print(" | cargador desenchufado");
  consola.println();
}

// Se llama una vez por segundo con la tension filtrada
void revisarCarga() {
  if (millis() < CARGA_ESPERA_INICIO_MS) return;

  // Conectar o desconectar la PC por USB cambia de donde se alimenta la C3 (y el
  // consumo de la bateria): no se mira hasta que la tension se estabiliza
  static bool usbAntes = Serial.isPlugged();
  if (Serial.isPlugged() != usbAntes) {
    usbAntes = !usbAntes;
    tCambioUsb = millis();
    consola.printf(">>> CARGA: PC %s, la deteccion espera %d s a que se estabilice la bateria\n",
                  usbAntes ? "conectada" : "desconectada", CARGA_ESPERA_USB_MS / 1000);
  }
  if (tCambioUsb && millis() - tCambioUsb < CARGA_ESPERA_USB_MS) {
    reiniciarHistorial();
    return;
  }

  historialBateria[histPos] = bateria;
  histPos = (histPos + 1) % CARGA_HISTORIAL_S;
  if (histCant < CARGA_HISTORIAL_S) histCant++;
  if (histCant < CARGA_HISTORIAL_S) return;

  float salto = promedioBateria(0) - promedioBateria(CARGA_SEPARACION_S);
  ultimoSalto = salto;

  if (estadoCarga == CARGA_NO) {
    if (salto >= CARGA_SALTO_V) cambiarCarga(bateria >= BATERIA_LLENA ? CARGA_LLENA : CARGA_CARGANDO);
  } else if (estadoCarga == CARGA_CARGANDO) {
    if (salto <= -CARGA_SALTO_V) cambiarCarga(CARGA_NO);
    else if (bateria >= BATERIA_LLENA) cambiarCarga(CARGA_LLENA);
  } else {   // CARGA_LLENA: la tension queda casi fija, solo se mira si baja
    if (salto <= -CARGA_SALTO_V || bateria < BATERIA_LLENA_SALIDA) cambiarCarga(CARGA_NO);
  }
}

// Se llama en cada vuelta de loop(): mide cada PERIODO_BATERIA_MS y decide el bloqueo
void revisarBateria() {
  static uint32_t tMedicion = 0, tBaja = 0, tCargada = 0, tAvisoSinMedicion = 0, tCarga = 0;
  uint32_t ahora = millis();
  if (ahora - tMedicion < PERIODO_BATERIA_MS) return;
  tMedicion = ahora;

  float v = medianaBateria(leerBateria());
  bateria = bateria == 0 ? v : bateria + 0.2f * (v - bateria);   // filtro: ~1 s
  actualizarBateriaMostrada();

  if (!bateriaMedible()) {
    tBaja = tCargada = 0;
    estadoCarga = CARGA_NO;
    reiniciarHistorial();
    if (ahora - tAvisoSinMedicion > 10000) {
      tAvisoSinMedicion = ahora;
      consola.printf(">>> BATERIA: no se puede medir (A2 = %.2f V): revisar el divisor. PROTECCION DESACTIVADA\n",
                    bateria / DIVISOR_BATERIA / factorBateria);
    }
    return;
  }

  if (ahora - tCarga >= 1000) {
    tCarga = ahora;
    revisarCarga();
  }

  if (!bateriaBaja) {
    if (bateria < BATERIA_BAJA) {
      if (!tBaja) tBaja = ahora;
      if (ahora - tBaja >= TIEMPO_BATERIA_MS) {
        guardarBloqueo(true);
        consola.printf(">>> BATERIA BAJA: %.2f V (< %.2f V). La mano va a HOME y queda bloqueada hasta cargar el guante.\n",
                      bateria, BATERIA_BAJA);
      }
    } else {
      tBaja = 0;
    }
  } else {
    if (bateria >= BATERIA_CARGADA) {
      if (!tCargada) tCargada = ahora;
      if (ahora - tCargada >= TIEMPO_BATERIA_MS) {
        guardarBloqueo(false);
        consola.printf(">>> BATERIA CARGADA: %.2f V. La mano vuelve a seguir al guante.\n", bateria);
      }
    } else {
      tCargada = 0;
    }
  }

  if (!avisoBateria && bateria < BATERIA_AVISO && ahora > CARGA_ESPERA_INICIO_MS) {
    avisoBateria = true;
    consola.printf(">>> BATERIA: %.2f V, queda poca carga (bloqueo a %.2f V)\n", bateria, BATERIA_BAJA);
  } else if (avisoBateria && bateria > BATERIA_AVISO + 0.1f) {
    avisoBateria = false;
  }
}

// Comando b: muestra la bateria; "b 3.95" corrige la medicion con lo que marca
// el tester entre B+ y B- (se guarda en la memoria)
void comandoBateria(const char *args) {
  float real = atof(args);
  if (real > 0) {
    float medida = 0;
    for (int k = 0; k < 10; k++) medida += leerBateria();
    medida /= 10;
    if (medida < BATERIA_SIN_MEDICION) {
      consola.println(">>> BATERIA: no se puede medir, no se corrige");
      return;
    }
    factorBateria *= real / medida;
    memoria.putFloat("factorB", factorBateria);
    bateria = bateriaMostrada = real;
    consola.printf(">>> BATERIA: corregida (factor %.3f) y guardada\n", factorBateria);
  }
  consola.printf(">>> BATERIA: %.3f V (mostrada %.3f V) | aviso < %.2f | bloqueo < %.2f | desbloqueo > %.2f | %s | %s",
                bateria, bateriaMostrada, BATERIA_AVISO, BATERIA_BAJA, BATERIA_CARGADA,
                !bateriaMedible() ? "NO SE PUEDE MEDIR" : bateriaBaja ? "BLOQUEADA (cargar)" : "OK",
                textoCarga(estadoCarga));
  uint32_t ahora = millis();
  if (ahora < CARGA_ESPERA_INICIO_MS)
    consola.println(" (todavia no mira: recien encendido)");
  else if (tCambioUsb && ahora - tCambioUsb < CARGA_ESPERA_USB_MS)
    consola.printf(" (todavia no mira: faltan %lu s por el USB)\n",
                  (unsigned long)((CARGA_ESPERA_USB_MS - (ahora - tCambioUsb)) / 1000));
  else
    consola.printf(" (salto %+.3f V; cargando si pasa %+.2f)\n", ultimoSalto, CARGA_SALTO_V);
}

// Ejecuta un comando (del monitor serie o de la pagina web)
void ejecutarComando(const char *linea) {
  char cmd = tolower(linea[0]);
  if (calPorConfirmar && (cmd == 's' || cmd == 'n')) responderCal(cmd == 's');
  else if (calPorConfirmar) consola.println(">>> BOTON CAL: responder s = calibrar | n = cancelar");
  else if (cmd == 'b') comandoBateria(linea + 1);
  else consola.println(">>> Comandos: b = ver bateria | b 3.95 = corregir con lo que marca el tester");
}

// Mensajes que mando la mano -> consola (monitor serie y pagina)
void revisarTextosMano() {
  char texto[TEXTO_LARGO];
  while (xQueueReceive(colaTextosMano, texto, 0) == pdTRUE) consola.printf("MANO: %s\n", texto);
}

void leerComandos() {
  static char linea[32];
  static uint8_t largo = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r' || c == '\n') {
      if (!largo) continue;
      linea[largo] = 0;
      largo = 0;
      ejecutarComando(linea);
    } else if (largo < sizeof(linea) - 1) {
      linea[largo++] = c;
    }
  }
}

// =====================================================
// PAGINA WEB
// El guante crea su propia red WiFi (punto de acceso, AP) en CANAL_ESPNOW: la
// radio es una sola y ESP-NOW tiene que seguir en el mismo canal. Desde
// la notebook: conectarse a AP_NOMBRE (clave AP_CLAVE) y abrir http://192.168.4.1
// (doble clic en notebook/"Conectar al guante.bat": ademas evita que Windows
// vuelva solo a la red de casa porque esta no tiene internet; para volver,
// notebook/"Volver a mi red.bat").
//   /        -> la pagina (pagina.h)
//   /estado  -> JSON con el estado y las lineas nuevas de la consola
//               (la pagina lo pide cada 500 ms)
//   /cmd?c=b -> ejecuta un comando, igual que escribirlo en el monitor serie
// El servidor se atiende en loop() mientras se espera el proximo envio, asi no
// corta la lectura de los sensores. Al abrir la pagina (una vez) puede atrasar
// uno o dos paquetes; la mano tolera TIMEOUT_SENAL_MS (500 ms) sin paquetes.
// =====================================================
WebServer servidor(80);
PaqueteGuante ultimoPaquete = {};   // copia del ultimo paquete enviado (para la pagina)
uint32_t ultimoTiempoLectura = 0;   // ms que tardo la ultima lectura de los sensores

#define WEB_LINEAS_POR_PEDIDO 15    // lineas de consola como maximo en cada /estado
char json[4096];
size_t jsonLargo = 0;

void jsonAgregar(const char *formato, ...) {
  if (jsonLargo >= sizeof(json) - 1) return;
  va_list args;
  va_start(args, formato);
  int n = vsnprintf(json + jsonLargo, sizeof(json) - jsonLargo, formato, args);
  va_end(args);
  if (n > 0) jsonLargo = jsonLargo + n < sizeof(json) - 1 ? jsonLargo + n : sizeof(json) - 1;
}

// Texto entre comillas, sin los caracteres que JSON no acepta
void jsonTexto(const char *t) {
  jsonAgregar("\"");
  for (; *t; t++) {
    unsigned char c = *t;
    if (c == '"' || c == '\\') jsonAgregar("\\%c", c);
    else if (c < 0x20 || c >= 0x80) jsonAgregar(" ");
    else jsonAgregar("%c", c);
  }
  jsonAgregar("\"");
}

void webPagina() {
  servidor.send_P(200, "text/html; charset=utf-8", PAGINA);
}

void webEstado() {
  uint32_t ahora = millis();
  bool hayMano = tEstadoMano && ahora - tEstadoMano < ESTADO_MANO_TIMEOUT_MS;
  uint32_t ok = ackOk, fail = ackFallidos;
  uint32_t esperaCal = ahora - tCalPorConfirmar;
  uint32_t segCal = calPorConfirmar && esperaCal < CAL_CONFIRMAR_MS ? (CAL_CONFIRMAR_MS - esperaCal) / 1000 : 0;

  // Lineas de consola que la pagina todavia no tiene (si se quedo atras o la
  // placa se reinicio, arranca por las que quedan guardadas)
  uint32_t desde = strtoul(servidor.arg("desde").c_str(), NULL, 10);
  if (desde > consola.total) desde = 0;
  if (consola.total - desde > CONSOLA_LINEAS) desde = consola.total - CONSOLA_LINEAS;

  jsonLargo = 0;
  json[0] = 0;
  jsonAgregar("{\"t\":%lu,\"bat\":%.2f,\"batMedible\":%d,\"batBaja\":%d,\"batAviso\":%.2f,"
              "\"batDesbloqueo\":%.2f,\"carga\":%d,\"salto\":%.3f,",
              (unsigned long)(ahora / 1000), bateriaMostrada, bateriaMedible(), bateriaMedible() && bateriaBaja,
              BATERIA_AVISO, BATERIA_CARGADA, estadoCarga, ultimoSalto);
  jsonAgregar("\"mano\":%d,\"manoCal\":%d,\"patron\":%d,\"calPregunta\":%d,\"calSeg\":%lu,",
              hayMano, hayMano && manoCalibrando, (int)manoPatron, calPorConfirmar, (unsigned long)segCal);
  jsonAgregar("\"camara\":%d,", modoCamara);
  jsonAgregar("\"parada\":%d,\"home\":%d,\"seq\":%lu,\"ack\":%.1f,"
              "\"lectura\":%lu,\"periodo\":%d,",
              paradaEmergencia, homeGuante, (unsigned long)ultimoPaquete.seq,
              ok + fail ? 100.0 * ok / (ok + fail) : 0.0, (unsigned long)ultimoTiempoLectura, PERIODO_ENVIO_MS);
  // Comunicacion y estado de la mano (info = 1 si la mano mando su estado hace poco)
  bool hayInfo = tInfoMano && ahora - tInfoMano < 2 * ESTADO_MANO_TIMEOUT_MS;
  // Calibracion: calLed = estado del LED CAL del guante (0 apagado, 1 esperando a la mano,
  // 2 calibrando, 3 terminada); paso/pasos/ind/rest/dur = lo que manda la mano
  jsonAgregar("\"calLed\":%d,\"calPaso\":%d,\"calPasos\":%d,\"calInd\":%d,\"calRest\":%u,\"calDur\":%u,",
              (int)ledCal, hayInfo ? calPasoMano : 0, hayInfo ? calPasosMano : 0, hayInfo ? calIndicacionMano : 0,
              (unsigned)calRestanteMano_ds, (unsigned)calDuracionMano_ds);
  jsonAgregar("\"hace\":%ld,\"lento\":%d,\"info\":%d,\"tension\":%.2f,\"tensEst\":%d,\"modo\":%d,"
              "\"recib\":%lu,\"perd\":%lu,\"r\":[",
              tEstadoMano ? (long)(ahora - tEstadoMano) : -1L, fallosSeguidos >= MANO_AUSENTE_FALLOS, hayInfo,
              manoTension_mV / 1000.0, manoEstadoTension, manoModo,
              (unsigned long)manoRecibidos, (unsigned long)manoPerdidos);
  for (int i = 0; i < CANT_FLEX; i++)
    jsonAgregar("%s%lu", i ? "," : "", (unsigned long)ultimoPaquete.resistencia[i]);
  jsonAgregar("],\"pot\":[");
  for (int i = 0; i < CANT_POT; i++) jsonAgregar("%s%d", i ? "," : "", ultimoPaquete.pot[i]);
  jsonAgregar("],\"lineas\":[");
  uint32_t hasta = desde;
  while (hasta < consola.total && hasta - desde < WEB_LINEAS_POR_PEDIDO &&
         jsonLargo < sizeof(json) - 2 * CONSOLA_LARGO - 32) {
    if (hasta > desde) jsonAgregar(",");
    jsonTexto(consola.linea(hasta));
    hasta++;
  }
  jsonAgregar("],\"hasta\":%lu}", (unsigned long)hasta);

  servidor.sendHeader("Cache-Control", "no-store");
  servidor.send_P(200, "application/json", json, jsonLargo);
}

void webComando() {
  char linea[32];
  strlcpy(linea, servidor.arg("c").c_str(), sizeof(linea));
  if (linea[0]) {
    consola.printf("[pagina] %s\n", linea);
    ejecutarComando(linea);
  }
  servidor.sendHeader("Cache-Control", "no-store");
  servidor.send(200, "text/plain", "ok");
}

// Botones de la pagina: hacen lo mismo que los del guante
//   /boton?b=parada -> activa / libera la parada de la pagina
//   /boton?b=home   -> igual que un toque del boton HOME
//   /boton?b=cal    -> igual que un toque del boton CAL (pregunta s/n)
//   /boton?b=guante | camara -> elige el modo (ver MODO CAMARA)
void webBoton() {
  String b = servidor.arg("b");
  if (b == "parada") {
    fijarParada(!paradaEmergencia, "PAGINA (PARADA)");
  } else if (b == "home") {
    alternarHome("PAGINA (HOME)");
  } else if (b == "cal") {
    pedirCalibracion("PAGINA (CAL)");
  } else if (b == "guante" || b == "camara") {
    fijarModoCamara(b == "camara");
  }
  servidor.sendHeader("Cache-Control", "no-store");
  servidor.send(200, "text/plain", "ok");
}

void iniciarWeb() {
  servidor.on("/", webPagina);
  servidor.on("/estado", webEstado);
  servidor.on("/cmd", webComando);
  servidor.on("/boton", webBoton);
  servidor.onNotFound([]() {   // cualquier otra direccion lleva a la pagina
    servidor.sendHeader("Location", "/");
    servidor.send(302, "text/plain", "");
  });
  servidor.begin();
  consola.printf("Pagina web: red WiFi \"%s\" (clave %s) -> http://%s\n",
                 AP_NOMBRE, AP_CLAVE, WiFi.softAPIP().toString().c_str());
}

void imprimirEncabezado() {
  consola.print("ENVIADO     tiempo     seq |");
  for (int i = 0; i < CANT_FLEX; i++) consola.printf("    R%d", i + 1);
  consola.print(" (ohm) |");
  for (int i = 0; i < CANT_POT; i++) consola.printf(" %5s", NOMBRE_POT[i]);
  consola.println(" | lect.  ACK ok | bateria");
}

void setup() {
  Serial.begin(115200);
  // USB nativo: sin monitor abierto, imprimir espera como maximo 1 ms y
  // descarta el texto (con el valor por defecto la salida se traba tras un
  // rato; con 0 la libreria se queda esperando para siempre)
  Serial.setTxTimeoutMs(1);
  delay(1500);

  consola.println("\n=== GUANTE: 8 FLEX + 10 POTENCIOMETROS -> ESP-NOW (ESP32-C3) ===");

  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);                     // I2C rapido: 21 lecturas por envio
  if (!ads.begin(0x48)) {
    consola.println("ERROR: ADS1115 no encontrado.");
    while (true) delay(1000);
  }
  ads.setGain(GAIN_ONE);                     // +-4.096 V
  ads.setDataRate(RATE_ADS1115_860SPS);      // lectura rapida (~1.2 ms)

  pinMode(MUX_S0, OUTPUT);
  pinMode(MUX_S1, OUTPUT);
  pinMode(MUX_S2, OUTPUT);
  pinMode(MUX_S3, OUTPUT);

  // Botones y LEDs. Si el boton de parada esta apretado al encender, arranca con
  // la parada activa; despues cada toque la cambia. HOME y CAL solo reaccionan a
  // un toque nuevo.
  pinMode(PIN_LED_PARADA, OUTPUT);
  pinMode(PIN_LED_HOME, OUTPUT);
  pinMode(PIN_LED_CAL, OUTPUT);
  iniciarBoton(botonParada);
  iniciarBoton(botonHome);
  iniciarBoton(botonCal);
  if (botonParada.estable) fijarParada(true, "BOTON PARADA");
  actualizarLeds();

  // Bateria: el bloqueo se recuerda aunque se apague el guante
  memoria.begin("guante", false);
  factorBateria = memoria.getFloat("factorB", 1.0f);
  bateriaBaja = memoria.getBool("batBaja", false);
  for (int k = 0; k < 10; k++) bateria += leerBateria();
  bateria /= 10;
  bateriaMostrada = bateria;
  if (bateriaMedible())
    consola.printf("Bateria: %.2f V (bloqueo < %.2f V, desbloqueo > %.2f V)%s\n", bateria, BATERIA_BAJA,
                  BATERIA_CARGADA, bateriaBaja ? " | BLOQUEADA: cargar el guante" : "");
  else
    consola.printf("ATENCION: no se puede medir la bateria (A2 = %.2f V): PROTECCION DESACTIVADA\n",
                  bateria / DIVISOR_BATERIA / factorBateria);

  // WiFi en modo AP + STA: STA es el que usa ESP-NOW (igual que antes) y AP es
  // la red propia del guante para la pagina web. Los dos en CANAL_ESPNOW
  // (la radio es una sola: si el canal no coincide, ESP-NOW deja de llegar)
  WiFi.mode(WIFI_AP_STA);
  if (!WiFi.softAP(AP_NOMBRE, AP_CLAVE, CANAL_ESPNOW, 0, AP_MAX_CLIENTES))
    consola.println("ERROR: no se pudo crear la red WiFi de la pagina (la clave tiene que tener 8 caracteres o mas)");
  WiFi.disconnect();
  esp_wifi_set_channel(CANAL_ESPNOW, WIFI_SECOND_CHAN_NONE);
  WiFi.setTxPower(POTENCIA_TX);   // despues de crear la red, para que quede en 8.5 dBm
  WiFi.setSleep(false);           // sin ahorro de energia del WiFi: no agrega retardo a ESP-NOW

  if (esp_now_init() != ESP_OK) {
    consola.println("ERROR: esp_now_init");
    while (true) delay(1000);
  }
  esp_now_register_send_cb(onEnviado);
  colaTextosMano = xQueueCreate(TEXTOS_MANO_EN_COLA, TEXTO_LARGO);
  esp_now_register_recv_cb(onRecibido);   // la mano avisa si esta calibrando

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, macReceptor, 6);
  peer.channel = CANAL_ESPNOW;
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) != ESP_OK) {
    consola.println("ERROR: esp_now_add_peer");
    while (true) delay(1000);
  }

  consola.printf("Mi MAC: %s  Canal: %d  Envio cada %d ms\n",
                WiFi.macAddress().c_str(), CANAL_ESPNOW, PERIODO_ENVIO_MS);
  iniciarWeb();
  consola.printf("Historial: 1 de cada %d paquetes enviados\n\n", HISTORIAL_CADA_N);
  imprimirEncabezado();
}

void loop() {
  static uint32_t proximoEnvio = millis();
  static PaqueteGuante p = {};

  leerComandos();
  revisarTextosMano();       // mensajes de la mano -> consola
  servidor.handleClient();   // pagina web (entre envio y envio)
  revisarBotones();
  actualizarLeds();
  seguirModoDeLaMano();      // modo elegido en el monitor de la mano (cam / guante)
  if ((int32_t)(millis() - proximoEnvio) < 0) return;
  proximoEnvio += PERIODO_ENVIO_MS;
  // Si el loop se atraso, se resincroniza en vez de mandar una rafaga de paquetes
  if ((int32_t)(millis() - proximoEnvio) >= 0) proximoEnvio = millis() + PERIODO_ENVIO_MS;

  uint32_t inicioLectura = millis();
  // (los botones se revisan entre sensor y sensor: la lectura tarda ~31 ms)
  for (int i = 0; i < CANT_FLEX; i++) {
    p.adc[i] = leerFlex(FLEX[i]);
    p.resistencia[i] = calcularResistencia(p.adc[i]);
    revisarBotones();
  }
  for (int i = 0; i < CANT_POT; i++) {
    p.pot[i] = leerPot(POT[i]);
    if (i % 3 == 0) revisarBotones();
  }
  revisarBateria();
  uint32_t tiempoLectura = millis() - inicioLectura;

  // Sin medicion de bateria no se bloquea la mano (el divisor podria estar suelto)
  p.bateria_mV = bateriaMedible() ? (uint16_t)lroundf(bateriaMostrada * 1000) : 0;
  p.bateriaBaja = bateriaMedible() && bateriaBaja;
  p.estadoCarga = estadoCarga;
  p.paradaEmergencia = paradaEmergencia;
  p.home = homeGuante;
  p.pedidosCal = pedidosCal;
  p.modoCamara = modoCamara;
  p.tipo = TIPO_GUANTE;
  p.seq++;
  p.t_ms = inicioLectura;
  // Mano sin responder: se manda 1 de cada MANO_AUSENTE_ENVIAR_CADA_N (ver onEnviado)
  if (fallosSeguidos < MANO_AUSENTE_FALLOS || p.seq % MANO_AUSENTE_ENVIAR_CADA_N == 0)
    esp_now_send(macReceptor, (uint8_t *)&p, sizeof(p));
  ultimoPaquete = p;                       // para la pagina web
  ultimoTiempoLectura = tiempoLectura;

  // Mientras se espera la respuesta del boton CAL no se imprime el historial
  // (para que la pregunta no se pierda entre las lineas)
  if (p.seq % HISTORIAL_CADA_N == 0 && !calPorConfirmar) {
    if (p.seq % (HISTORIAL_CADA_N * 40) == 0) imprimirEncabezado();
    uint32_t ok = ackOk, fail = ackFallidos;
    consola.printf("ENVIADO  %8.2f s  #%6lu |", p.t_ms / 1000.0, (unsigned long)p.seq);
    for (int i = 0; i < CANT_FLEX; i++) consola.printf(" %5lu", (unsigned long)p.resistencia[i]);
    consola.print("       |");
    for (int i = 0; i < CANT_POT; i++) consola.printf(" %5d", p.pot[i]);
    consola.printf(" | %2lu ms  %5.1f%% | %4.2f V%s%s%s%s\n", (unsigned long)tiempoLectura,
                  ok + fail ? 100.0 * ok / (ok + fail) : 0.0, bateriaMostrada,
                  p.bateriaBaja ? " BAJA" : "",
                  estadoCarga == CARGA_CARGANDO ? " cargando" : estadoCarga == CARGA_LLENA ? " llena" : "",
                  paradaEmergencia ? " | PARADA" : "", homeGuante ? " | HOME" : "");
  }
}
