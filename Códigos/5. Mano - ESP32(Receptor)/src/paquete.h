// =====================================================
// PAQUETE ESP-NOW GUANTE -> MANO
// IMPORTANTE: este archivo esta COPIADO en los dos proyectos
//   5. Guante - ESP32-C3(Transmisor)/src/paquete.h
//   5. Mano - ESP32(Receptor)/src/paquete.h
// Si se cambia uno, copiarlo igual en el otro. Si no coinciden,
// el receptor descarta los paquetes y avisa "paquete de largo distinto".
// (Los paquetes de la PAGINA WEB estan al final: PaqueteGuante y PaqueteMano
// son los de antes, asi que el guante anda tambien con una mano que tenga el
// programa anterior a la pagina web, y al reves, solo que sin esos agregados.)
// =====================================================
#pragma once
#include <stdint.h>

// Canal WiFi de ESP-NOW (igual en las dos placas)
#define CANAL_ESPNOW 1

#define TIPO_GUANTE 5

// Cantidad de sensores flex del guante: 1-5 dedos, 6 muneca adelante,
// 7 y 8 costados de la muneca (el 8, del lado del pulgar, no tiene servo:
// el receptor lo usa para separar el costado del movimiento hacia adelante).
#define CANT_FLEX 8

// Potenciometros del mecanismo de cada dedo (2 por dedo), en este orden:
//   pot[0..4] base  (apertura lateral): pulgar, indice, medio, anular, menique
//   pot[5..9] arriba (flexion del nudillo): pulgar, indice, medio, anular, menique
// El dedo medio se manda igual aunque por ahora la mano no lo use.
#define CANT_POT 10
#define POT_BASE   0   // primer potenciometro de la base
#define POT_ARRIBA 5   // primer potenciometro de arriba

// Cada cuantos paquetes se imprime una linea de historial.
// Los dos lados imprimen los MISMOS numeros de secuencia
// (multiplos de este valor) para poder comparar linea a linea.
#define HISTORIAL_CADA_N 5

typedef struct __attribute__((packed)) {
  uint8_t  tipo;                     // TIPO_GUANTE
  uint32_t seq;                      // numero de secuencia (detecta paquetes perdidos)
  uint32_t t_ms;                     // millis() del transmisor al medir
  int16_t  adc[CANT_FLEX];           // lecturas del ADS1115 (filtradas con mediana)
  uint32_t resistencia[CANT_FLEX];   // resistencia de cada flex en ohms
  int16_t  pot[CANT_POT];            // lectura de cada potenciometro (cuentas del ADS, 3.3 V = ~26400)
  uint16_t bateria_mV;               // tension de la bateria del guante (0 = no se puede medir)
  uint8_t  bateriaBaja;              // 1: bateria descargada -> la mano va a HOME y no sigue
                                     // al guante hasta que se cargue (lo decide el transmisor)
  uint8_t  estadoCarga;              // CARGA_NO / CARGA_CARGANDO / CARGA_LLENA (deducido de la
                                     // tension: ver CARGA en el transmisor)
  // Botones del guante (se manda el ESTADO en cada paquete: si se pierde uno no pasa nada)
  uint8_t  paradaEmergencia;         // 1: boton de parada apretado (con retencion): servos quietos
  uint8_t  home;                     // 1: HOME pedido con el boton (se apreta otra vez para salir)
  uint8_t  pedidosCal;               // sube 1 cada vez que se aprieta el boton de calibracion
                                     // (el receptor calibra cuando cambia, igual que con c)
  uint8_t  modoCamara;               // 1: MODO CAMARA (elegido en la pagina): la mano NO sigue a
                                     // los sensores del guante, sigue a la camara de la PC (por
                                     // USB); la parada y HOME del guante siguen andando. 0: modo guante
} PaqueteGuante;

// Estado del cargador de la bateria del guante
enum { CARGA_NO = 0, CARGA_CARGANDO = 1, CARGA_LLENA = 2 };

// =====================================================
// PAQUETE DE VUELTA MANO -> GUANTE (para el LED de calibracion)
// El receptor lo manda cada 100 ms (y en cuanto empieza o termina una
// calibracion) a la MAC de la que le llegan los paquetes del guante.
// =====================================================
#define TIPO_MANO 6

typedef struct __attribute__((packed)) {
  uint8_t tipo;         // TIPO_MANO
  uint8_t calibrando;   // 1: hay una calibracion en curso (boton, c o m)
  uint8_t patronLed;    // que hacer en la fase actual (patron del LED de calibracion)
} PaqueteMano;

// Patron del LED de calibracion segun lo que hay que hacer en cada fase
enum {
  LED_CAL_NO = 0,       // sin calibracion
  LED_CAL_QUIETA,       // parpadeo LENTO: mano abierta, muneca derecha, quieta
  LED_CAL_MOVER,        // parpadeo RAPIDO: hacer el movimiento que sigue (cerrar la mano,
                        //   muneca adelante / al menique / al pulgar)
  LED_CAL_SEPARAR,      // DOBLE DESTELLO: abrir y separar los dedos
};

// =====================================================
// PAGINA WEB DEL GUANTE
// Paquetes nuevos (con su propio tipo y largo: una placa que no los conoce
// los descarta sin problema):
//   mano -> guante  PaqueteManoEstado  cada 500 ms (200 ms calibrando): tension de los servos,
//                                      que esta haciendo y en que paso de la calibracion esta
//                                      (la pagina guia la calibracion con esto)
//   mano -> guante  PaqueteTexto       los mensajes de la mano (sin el historial RECIBIDO),
//                                      para verlos en la consola de la pagina
// =====================================================
#define TIPO_MANO_ESTADO 7
#define TIPO_TEXTO       9

// Tension de los servos (proteccion por baja tension de la mano)
enum {
  TENSION_SIN_MEDIR = 0,   // fuente apagada o divisor desconectado: proteccion desactivada
  TENSION_OK,
  TENSION_BAJA,            // por debajo del aviso: los servos pierden fuerza
  TENSION_FALLA,           // estuvo por debajo de la critica: en HOME hasta rearmar (h o HOME)
  TENSION_CORTE,           // estuvo por debajo del corte: servos apagados (sueltos)
};

// Que esta haciendo la mano (el primero que corresponda, en este orden)
enum {
  MODO_SIGUIENDO = 0,      // sigue al guante
  MODO_PARADA,             // parada de emergencia: quieta donde esta
  MODO_CALIBRANDO,         // calibracion guiada (c, m o boton CAL)
  MODO_FALLA_TENSION,      // en HOME por tension baja (o servos apagados)
  MODO_BATERIA_GUANTE,     // en HOME por la bateria del guante
  MODO_ESPERANDO_CERO,     // en HOME esperando el cero (HOME -> HOME en el guante)
  MODO_HOME_BOTON,         // en HOME por el boton HOME del guante (o de la pagina)
  MODO_HOME_MANUAL,        // en HOME por el comando h
  MODO_HOME,               // en HOME por otro motivo (arrancando, volviendo de sin senal)
  MODO_CAMARA,             // modo camara: sigue a la camara de la PC (angulos por USB)
  MODO_CAMARA_ESPERANDO,   // modo camara: en HOME esperando cuadros de la PC
  MODO_CAMARA_SUELTOS,     // modo camara: servos sueltos (tecla X en la PC; H los vuelve a prender)
};

typedef struct __attribute__((packed)) {
  uint8_t  tipo;            // TIPO_MANO_ESTADO
  uint16_t tension_mV;      // V+ de los servos (filtrada)
  uint8_t  estadoTension;   // TENSION_...
  uint8_t  modo;            // MODO_...
  uint32_t recibidos;       // paquetes del guante que llegaron a la mano
  uint32_t perdidos;        // paquetes del guante que no llegaron (huecos en seq)
  // Calibracion guiada (todo en 0 si no hay una en curso)
  uint8_t  calPaso;         // paso actual, de 1 a calPasos
  uint8_t  calPasos;        // pasos en total (boton CAL: 3 de dedos + 7 de muneca = 10)
  uint8_t  calIndicacion;   // que hacer ahora: CAL_IND_...
  uint16_t calRestante_ds;  // tiempo que falta en este paso (decimas de s); CAL_ESPERA_N = espera n (mp)
  uint16_t calDuracion_ds;  // lo que dura este paso (decimas de s)
  uint8_t  modoCamara;      // modo en que esta la mano (1 = camara). Se puede cambiar tambien
                            // desde el monitor de la mano (cam / guante): el guante lo adopta
                            // para que la pagina muestre el modo real
} PaqueteManoEstado;

// Que hay que hacer en cada paso de la calibracion (la pagina tiene el texto)
enum {
  CAL_IND_NADA = 0,
  CAL_IND_ABIERTA,          // mano abierta, dedos estirados y juntos, muneca derecha, quieta
  CAL_IND_CERRAR,           // cerrar la mano fuerte, doblando los nudillos
  CAL_IND_CERRAR_MUNECA,    // cerrar la mano y despues muneca adelante, al menique y al pulgar (c)
  CAL_IND_SEPARAR,          // abrir la mano y separar los dedos al maximo
  CAL_IND_MUN_CENTRO,       // muneca derecha y quieta
  CAL_IND_MUN_ADELANTE,     // muneca hacia adelante, al maximo
  CAL_IND_MUN_VOLVER,       // volver la muneca al centro
  CAL_IND_MUN_MENIQUE,      // muneca al costado del menique, al maximo
  CAL_IND_MUN_PULGAR,       // muneca al costado del pulgar, al maximo
};
#define CAL_ESPERA_N 0xFFFF

#define TEXTO_LARGO 200     // una linea (lo que sobra se corta); se manda solo hasta el 0
typedef struct __attribute__((packed)) {
  uint8_t tipo;                     // TIPO_TEXTO
  char    texto[TEXTO_LARGO];       // terminado en 0
} PaqueteTexto;
