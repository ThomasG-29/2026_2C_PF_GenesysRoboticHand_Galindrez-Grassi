<a id="top"></a>
 
<p align="center">
  <img src="Multimedia/banner-genesys.png" alt="Genesys — Mano humanoide robótica controlada mediante un guante" width="100%">
</p>
 
<div align="center">
 
# Genesys - Mano humanoide robótica
 
### Mano humanoide robótica de 15 grados de libertad controlada remotamente mediante un guante
 
<img src="https://github.com/JonatanBogadoUNLZ/PPS-Jonatan-Bogado/blob/9952aac097aca83a1aadfc26679fc7ec57369d82/LOGO%20AZUL%20HORIZONTAL%20-%20fondo%20transparente.png?raw=true" alt="Universidad Nacional de Lomas de Zamora — Facultad de Ingeniería" width="420">
 
<br>
 
**Universidad Nacional de Lomas de Zamora · Facultad de Ingeniería**
 
<br>
 
<table>
  <tr><td><b>Tipo</b></td><td>Proyecto Final (PF)</td></tr>
  <tr><td><b>Año / Cuatrimestre</b></td><td>2026 / 2C</td></tr>
  <tr><td><b>Período</b></td><td>Agosto – Diciembre 2026</td></tr>
  <tr><td><b>Carrera</b></td><td>Ingeniería Mecatrónica</td></tr>
  <tr><td><b>Materia</b></td><td>Proyecto en Ingeniería Mecatrónica</td></tr>
  <tr><td><b>Docentes</b></td><td>Ezequiel Blanca · Cristian Leandro Lukaszewicz · Juan Ignacio Szombach</td></tr>
  <tr><td><b>Autores</b></td><td>GRASSI, Mayra Anabel — 40975325<br>GALINDREZ, Thomas Agustin — 43320779</td></tr>
</table>
 
</div>
 
---
 
## Índice
 
<table>
<tr>
<td valign="top">
 
1. [Introducción / Objetivo](#introduccion)
2. [Brief](#brief)
3. [Descripción técnica](#descripcion-tecnica)
4. [Arquitectura del sistema](#arquitectura)
5. [Instrucciones de uso](#instrucciones)
6. [Tecnologías utilizadas](#tecnologias)
7. [Listado de componentes y costos](#componentes)
8. [Planificación](#planificacion)
9. [Esquemáticos / Planos](#esquematicos)
10. [Fotos / Videos](#multimedia)
11. [Mejoras futuras](#mejoras)
12. [Estructura del repositorio](#estructura)
13. [Autores](#autores)
 
</td>
</tr>
</table>
 
---
 
<a id="introduccion"></a>
## Introducción / Objetivo
 
El proyecto se enfoca en el diseño y materialización de una mano robótica que se acerque lo mejor posible a una mano anatómica humana, utilizando diferentes tipos de actuadores y combinando sistemas de múltiple índole para lograrlo, teniendo la posibilidad de manejar la misma mediante una mano humana de forma remota.
 
**Objetivo general:** diseñar, construir y poner en funcionamiento un prototipo de mano robótica antropomórfica de cinco dedos y muñeca, accionada por tendones, que copie en tiempo real los movimientos de la mano de un operador medidos con un guante sensorizado y transmitidos de forma inalámbrica.
 
> [!NOTE]
> Este dispositivo en completo está orientado para poder realizar trabajos en **entornos peligrosos o difíciles de acceder**, en los cuales la habilidad manual de una persona sea importante, permitiendo entonces la conservación de esta.
 
<p align="right"><a href="#top">↑ Volver arriba</a></p>
 
---
 
<a id="brief"></a>
## Brief
 
### Descripción
El proyecto **Genesys** consiste en el diseño y construcción de una mano robótica con forma humana que copia, **en tiempo real**, los movimientos de la mano de una persona. Estos movimientos se realizan mediante un guante con sensores en cada articulación de los dedos y muñeca, permitiendo que una persona, al colocarse el guante, pueda mover su mano y la mano pueda imitar estos movimientos de manera remota y a distancia.
 
Para lograr esto, la mano y el guante tienen sus circuitos y programaciones independientes, pero se encuentran comunicados entre sí, siendo el guante el que **transmite** los datos y la mano la que los **recibe** para luego traducirlos en los movimientos correspondientes.
 
### Finalidad
El objetivo es poder **agarrar y mover objetos a distancia**, sin tener que estar físicamente al lado de ellos. La persona trabaja cómoda y segura con el guante puesto, y la mano robótica hace el trabajo donde haga falta.
 
Esto puede ser de utilidad, por ejemplo, en espacios confinados en donde el acceso es peligroso, incómodo o inaccesible para el ser humano:
 
| Radiación | Gases tóxicos | Temperaturas extremas | Espacios confinados |
|:---:|:---:|:---:|:---:|
| Reactores nucleares y sectores con radiación | Ambientes con presencia de gases tóxicos | Temperaturas muy bajas o muy elevadas | Cualquier sector donde peligre la salud o la vida de las personas |
 
> [!TIP]
> La idea central es que manejar el robot sea **tan natural como mover la propia mano** y que no haga falta aprender botones ni comandos.
 
### Funcionamiento
 
**1. La persona mueve la mano.**
El guante tiene sensores a lo largo de cada dedo que detectan cuánto se cierra o abre y hacia qué lado se mueve. Una pequeña caja en la muñeca, con su circuito y batería propia, junta esa información.
 
**2. El guante envía la orden.**
La caja manda los movimientos por radio a la mano robótica, en una fracción de segundo. No necesita internet ni cables entre ambos.
 
**3. La mano robótica copia el gesto.**
En el antebrazo de la mano hay 15 pequeños servomotores que funcionan como músculos: tiran de los dedos mediante hilos resistentes para abrirlos o cerrarlos, igual que una mano humana con sus tendones y músculos.
 
```mermaid
flowchart LR
    U(["Mano del operador"]) --> S
    subgraph G["GUANTE"]
        S["Sensores en<br/>dedos y muñeca"] --> E1["ESP32-C3<br/>transmisor"]
        B["Botones de control"] --> E1
    end
    E1 -. "Radio · ESP-NOW" .-> E2
    subgraph M["MANO ROBÓTICA"]
        E2["ESP32<br/>receptor"] --> SV["Servomotores"] --> D["Dedos y muñeca<br/>(tendones de hilo)"]
    end
```
 
> [!IMPORTANT]
> **Por seguridad, el guante tiene botones propios:**
> - **Parada de emergencia:** detiene el robot al instante.
> - **Home:** vuelve la mano a la posición inicial.
> - **Calibración:** ajusta el guante a la mano de cada usuario, calibrando los movimientos de cada dedo.
 
### Alcance
 
<table>
<tr>
<th width="60%">Incluye</th>
<th width="40%">No incluye</th>
</tr>
<tr>
<td valign="top">
 
**Mano robótica**
- Mecanismo de comando de cada dedo individual con 2 GDL cada uno (falange 1 y falange 3), en los 5 dedos.
- Mecanismo de articulación de muñeca con 2 GDL.
- Software integrador para el control de los actuadores de manera individual.
- Secuencias preprogramadas de apertura-cierre acorde al software (rutina de HOME y barridos de prueba por canal).
 
**Dispositivo de comando**
- Control de los actuadores, copiando movimientos del usuario mediante un guante sensorizado.
- Colocación ergonómica adaptable a una mano humana, con calibración por usuario.
 
**Funciones agregadas (fuera de lo comprometido)**
- Apertura lateral (abducción) de índice, meñique y pulgar.
- Botones de parada de emergencia, HOME y calibración.
- Monitoreo de la batería del guante.
- Control alternativo de la mano por cámaras con visión artificial.
 
</td>
<td valign="top">
 
- Mano robótica alimentada mediante batería.
- Dispositivo de traslación de la mano.
- Cámara para visualización del sector.
- Acople de la mano como herramienta de robots industriales (queda como mejora futura).
 
</td>
</tr>
</table>
 
> [!NOTE]
> Todos los ítems comprometidos en la propuesta final se cumplieron.
 
<p align="right"><a href="#top">↑ Volver arriba</a></p>
 
---
 
<a id="descripcion-tecnica"></a>
## Descripción técnica
 
### Diseño mecánico
 
La mano es **antropomórfica y accionada por tendones**: los motores están en el antebrazo y tiran de hilos que recorren cada dedo, como los músculos y tendones de la mano humana. Así los dedos quedan livianos y delgados, y se pueden usar servos estándar con buena fuerza de agarre.
 
Las falanges se nombran desde la punta: **F1** es la distal (la punta), **F2** la media, **F3** la proximal y **F4** la base que se une a la palma y gira para la abducción. F1 y F2 se mueven juntas con un solo motor, como la DIP y la PIP humanas. Medio y anular no tienen abducción porque en la mano humana ese movimiento es pequeño, lo que simplifica el mecanismo y ahorra espacio en el antebrazo.
 
| Dedo | F1 (cierre de F1–F2) | F3 (nudillo) | F4 (abducción) | GDL |
|---|:---:|:---:|:---:|:---:|
| Pulgar | MG92B | MG92B | MG90S | 3 |
| Índice | MG92B | MG92B | MG92B | 3 |
| Medio | MG92B | MG92B | — | 2 |
| Anular | MG92B | MG92B | — | 2 |
| Meñique | MG92B | MG92B | MG92B | 3 |
| Muñeca | 2 × DS3225 en diferencial (flexión y desviación lateral) | | | 2 |
| **Total** | | | | **15** |
 
**Transmisión por tendones**
- Cada articulación tiene un hilo de cierre directo y un hilo de apertura con resorte de tracción (Resortécnica F17).
- Hilo multifilamento trenzado de 0,35 mm (carga de rotura 44,5 kg), guiado por conductos de PTFE y guías impresas.
- Poleas de 9 mm de radio de garganta, con el hilo ajustado por tornillos M3 y alojamiento para las palancas originales del servo (recortadas a medida), que evita que el estriado se barra.
- Articulaciones sobre rodamientos MR106ZZ (6 × 10 × 3 mm), con topes de cierre de unos 78° (F1–F2), 72° (F2–F3) y 74° (F3–F4).
 
**Problema de acople entre falanges y su solución.** En la primera versión, al flexionar F3 los hilos de F1 se estiraban porque no pasaban por el eje neutro de la articulación: con F3 a 90°, el motor de F1 tenía que girar unos 126° solo para acompañar, lo que dejaba apenas 54° para cerrar el dedo. Primero se compensó por software, pero el margen no alcanzaba, así que se rediseñó F3 (y la F4 del pulgar, versión 2.3, con una nueva guía de tendones con tubos de PTFE) para que los hilos pasen por el eje neutro. Con esto ningún motor interfiere con otro y cada servo dispone de su rango completo.
 
**Muñeca diferencial.** Dos servos DS3225 (A y B) mueven un diferencial de engranajes cónicos de módulo 1,5, enlazados con poleas GT2 de 6 mm y correas de 188 mm (entrecentro de 58 mm). Para la flexión (P) los motores giran en sentidos opuestos y para la desviación lateral (L) en el mismo sentido:
 
```
A = 90 + (P − 90) + (L − 90)
B = 90 − (P − 90) + (L − 90)
```
 
Así los dos servos comparten la carga y se duplica el par disponible. Rangos: flexión de 70° a 110° y lateral de 76° (hacia el pulgar) a 120° (hacia el meñique), con HOME en 90° / 90°.
 
**Grips de agarre.** Las falanges F1, F2 y F3 tienen grips de material flexible que copian su forma por dentro y se colocan a presión. Se verificó en CAD que no reducen el recorrido de las falanges. Se eligió TPS (Sensaflex, 91 ShA) frente a TPU de 95 ShA por ser más fácil de imprimir y tener un tacto similar a la silicona.
 
**Guante de control.** Los sensores flex se fijan al guante con abrojo. Sobre cada dedo hay un mecanismo de eslabones con dos potenciómetros: el de la base, a la altura del nudillo, mide la abducción, y el del medio mide la flexión de F3. Todos los sensores llegan a la carcasa impresa de la muñeca, que aloja la placa, la batería, el encendido, los botones y los LEDs.
 
**Fabricación.** Las piezas estructurales se imprimieron en ABS (Print A Lot) con una Bambu Lab P1S, y los grips de agarre de yemas, falanges y palma en TPS flexible (Sensaflex). El modelado se hizo en Autodesk Inventor 2026.
 
### Diseño electrónico
 
La electrónica se armó con módulos comerciales sobre placa experimental. Los esquemas de interconexión están hechos en Fritzing (ver [Esquemáticos](#esquematicos)).
 
**Guante (transmisor):** un ESP32-C3 SuperMini lee 8 sensores flex y 10 potenciómetros mediante dos multiplexores CD74HC4067 y un conversor ADS1115 de 16 bits por I²C. Se usó el ADS1115 en lugar del ADC interno de 12 bits porque los flex cambian poco entre estirado y doblado (unas 1000 cuentas en las pruebas). Se alimenta con una batería LiPo de 1000 mAh, un módulo TP4056 con elevador a 5 V e indicador de carga.
 
<details>
<summary><b>Conexiones del guante (clic para desplegar)</b></summary>
<br>
 
| Función | Conexión |
|---|---|
| Bus I²C (ADS1115, dirección 0x48) | SDA GPIO 8 · SCL GPIO 9 |
| Selección de canal de los multiplexores | S0 GPIO 10 · S1 GPIO 2 · S2 GPIO 3 · S3 GPIO 4 (compartidas) |
| Multiplexor 1 (flex y potenciómetros de base) | Entrada A0 del ADS1115 |
| Multiplexor 2 (potenciómetros de nudillo) | Entrada A1 del ADS1115 |
| Batería (divisor 10 kΩ / 10 kΩ) | Entrada A2 del ADS1115 |
| Botón de parada (con retención) y su LED | GPIO 5 · GPIO 0 |
| Botón de HOME y su LED | GPIO 7 · GPIO 6 |
| Botón de calibración y su LED | GPIO 21 · GPIO 20 |
 
Cada sensor flex forma un divisor con una resistencia fija de 10 kΩ. Los botones usan la resistencia de pull-up interna y cada LED lleva una resistencia de 1 kΩ.
 
</details>
 
**Mano (receptor):** una NodeMCU ESP32 de 38 pines controla los 15 servos a través de un PCA9685 por I²C (SDA GPIO 21, SCL GPIO 22, dirección 0x40, 50 Hz). Se alimenta con una fuente conmutada de 5 V / 20 A (100 W) conectada con cable de 12 AWG, con un banco de 4 × 2200 µF + 100 nF junto al PCA9685. El ESP32 toma los 5 V de la fuente a través de un diodo Schottky 1N5819, que evita que circule corriente hacia el USB cuando se usa el control por cámara, y tiene junto a su entrada un capacitor de 2200 µF y uno de 100 nF que evitan reinicios cuando arrancan varios motores a la vez. Un módulo sensor de tensión (divisor 30 kΩ / 7,5 kΩ) en el GPIO 34 monitorea la tensión de los servos. La fuente, el PCA9685 y el ESP32 comparten la masa.
 
<details>
<summary><b>Asignación de canales del PCA9685 (clic para desplegar)</b></summary>
<br>
 
| Canal | Código | Articulación | Servo | Mín | Máx | HOME | Pulso 0–180° [µs] |
|:---:|:---:|---|:---:|:---:|:---:|:---:|:---:|
| 0 | IF3 | Índice, nudillo | MG92B | 0 | 90 | 0 | 500–2700 |
| 1 | IF1 | Índice, F1 | MG92B | 0 | 160 | 0 | 500–2700 |
| 2 | IF4 | Índice, abducción | MG92B | 0 | 90 | 90 | 500–2700 |
| 3 | PF3 | Pulgar, nudillo | MG92B | 30 | 115 | 30 | 500–2700 |
| 4 | PF1 | Pulgar, F1 | MG92B | 0 | 140 | 0 | 500–2700 |
| 5 | PF4 | Pulgar, apertura | MG90S | 15 | 95 | 15 | 500–2660 |
| 6 | MF3 | Medio, nudillo | MG92B | 0 | 90 | 0 | 500–2700 |
| 7 | MF1 | Medio, F1 | MG92B | 0 | 140 | 0 | 500–2700 |
| 8 | AF3 | Anular, nudillo | MG92B | 0 | 85 | 0 | 500–2700 |
| 9 | AF1 | Anular, F1 | MG92B | 0 | 130 | 0 | 500–2700 |
| 10 | MÑF3 | Meñique, nudillo | MG92B | 0 | 90 | 0 | 500–2700 |
| 11 | MÑF1 | Meñique, F1 | MG92B | 0 | 130 | 0 | 500–2700 |
| 12 | MÑF4 | Meñique, abducción | MG92B | 90 | 150 | 90 | 500–2700 |
| 13 | McaB | Muñeca, servo A | DS3225 | 70 | 120 | 90 | 500–2500 |
| 14 | McaF | Muñeca, servo B | DS3225 | 70 | 120 | 90 | 500–2500 |
| 15 | — | Libre | — | — | — | — | — |
 
Los valores son grados de comando al servo, medidos sobre la mano armada. Superarlos fuerza los tendones o los topes.
 
</details>
 
### Firmware
 
Hay dos programas en C++ (framework Arduino para ESP32), uno por equipo. Ambos comparten el archivo `paquete.h`, que define los paquetes ESP-NOW y debe ser idéntico en los dos.
 
- **Guante:** cada 40 ms recorre los multiplexores, toma la mediana de 3 lecturas de cada flex, calcula su resistencia, mide la batería (cada 200 ms), lee los botones y envía todo por ESP-NOW. No interpreta los sensores: los manda tal cual.
- **Mano:** guarda la calibración de cada usuario en la memoria no volátil, convierte cada lectura en el ángulo de su servo, lo recorta a sus límites y limita la velocidad a 250°/s (60°/s al ir a HOME). Actualiza el PCA9685 cada 10 ms y resuelve la muñeca separando la flexión del movimiento lateral antes de aplicar la mezcla diferencial.
- **Comunicación:** ESP-NOW en el canal 1, con el guante transmitiendo a 8,5 dBm (con la potencia por defecto de 19,5 dBm el C3 perdía paquetes). Los botones viajan como estado en cada paquete, así que perder uno no hace perder una orden. La mano devuelve cada 100 ms la fase de calibración para el LED del guante.
- **Interfaz web:** permite calibrar, ir a HOME, activar la parada y elegir el modo de control (**Remoto guante** o **Remoto cámaras**). Al elegir un modo el otro queda desactivado para no recibir comandos duplicados; la parada y HOME siguen activas en todos los modos. Muestra la tensión de los servos, la posición de cada servo, el estado de la comunicación y la batería del guante.
- **Control por cámara (agregado):** un programa en Python con MediaPipe Hand Landmarker detecta los 21 puntos de la mano del operador, calcula el ángulo de cada articulación y lo envía al ESP32 por USB serie a 115200 baudios. La versión 2 usa dos cámaras (frente y costado) y promedia los ángulos de ambas vistas, sin necesidad de calibración estéreo. Si no llegan cuadros durante 2 s, la mano va a HOME.
 
<details>
<summary><b>Estados y protecciones de la mano (clic para desplegar)</b></summary>
<br>
 
| Estado | Se entra cuando | Comportamiento de la mano |
|---|---|---|
| Espera en HOME | Al encender, hasta que el guante está conectado y calibrado | Quieta en HOME |
| Siguiendo | Guante conectado y calibrado | Copia los movimientos del guante |
| HOME pedido | Botón HOME | Va a HOME despacio y espera otro toque |
| Parada de emergencia | Botón de parada (con retención) | Servos quietos donde están; tiene prioridad sobre todo |
| Sin señal | Sin paquetes durante 500 ms | Va a HOME y retoma al volver la señal |
| Batería baja | Batería del guante < 3,40 V durante 5 s (aviso desde 3,60 V) | Va a HOME y no sigue hasta cargar por encima de 3,90 V |
| Tensión baja | Tensión de servos < 4,6 V | Aviso; la mano sigue al guante |
| Tensión crítica | Tensión de servos < 4,3 V | Va a HOME y suelta el objeto |
| Corte | Tensión de servos < 3,9 V | Se cortan los pulsos: servos sin fuerza |
| Calibrando | Botón CAL o interfaz web | Guía al usuario con el LED o la interfaz web |
 
Los umbrales de tensión de servos tienen que mantenerse al menos 150 ms seguidos. Cuando la tensión vuelve a superar 4,8 V, la mano se rearma con el botón HOME.
 
</details>
 
### Cálculos principales
 
| Cálculo | Resultado |
|---|---|
| Tensión máxima en un tendón (MG92B, 3,1 kg·cm, polea de 9 mm) | ≈ 33,8 N · coeficiente de seguridad del hilo ≈ 12,9 |
| Resorte de apertura F17 (k = 0,195 N/mm, F₀ = 2,79 N) con el dedo extendido | ≈ 3,2 N · ≈ 9,5 % del par de bloqueo del servo |
| Par de la muñeca (2 × DS3225 en diferencial) | 4,8 N·m disponibles vs. 0,25 N·m necesarios (coef. 19,2) |
| Carga máxima estimada sosteniendo con la muñeca | ≈ 1,5 kg (con coeficiente de seguridad 2) |
| Consumo de la mano en el peor caso (todos los servos bloqueados) | ≈ 16,3 A / 80 W, dentro de los 20 A / 100 W de la fuente (margen del 25 %) |
| Caída de tensión por un pico de 1 A durante 1 ms (8800 µF) | ≈ 0,11 V |
| Tiempo de cierre completo de un dedo (límite de 250°/s) | ≈ 0,64 s |
| Consumo del guante | ≈ 100–140 mA en 5 V |
| Autonomía del guante | 3,6 h estimadas · 2,5 h medidas · carga completa en 2 h 20 min |
 
### Resultados
 
| Indicador | Valor |
|---|---|
| Frecuencia de actualización | 25 paquetes/s del guante · 100 actualizaciones/s de los servos |
| Latencia guante → movimiento de la mano | 150 ms (± 35 ms), medida cuadro a cuadro en video a 30 fps |
| Entrega de paquetes ESP-NOW | 100 % a 8,5 dBm |
| Alcance de radio sin pérdida de paquetes | 5 m |
| Objetos sostenidos en los ensayos | Pinza, pelacables, botella y rollo de tanza |
 
<p align="right"><a href="#top">↑ Volver arriba</a></p>
 
---
 
<a id="arquitectura"></a>
## Arquitectura del sistema
 
El sistema tiene dos equipos autónomos, cada uno con su microcontrolador, su alimentación y su programa: **el guante mide y transmite, la mano recibe y actúa**. Un tercer camino opcional reemplaza al guante por una PC con cámaras. Concentrar la calibración en la mano permite que un usuario nuevo solo tenga que recalibrar, sin reprogramar el guante.
 
| Entradas | Procesamiento / Control | Salidas | Interfaz |
|---|---|---|---|
| 8 sensores flex de 2,2" (flexión de dedos y muñeca) | ESP32-C3 SuperMini en el guante (lectura, filtrado y envío) | 13 servos para los dedos (12 MG92B y 1 MG90S) | Interfaz web de la mano (control, modos y diagnóstico) |
| 10 potenciómetros RV09 (abducción y flexión del nudillo) | NodeMCU ESP32 en la mano (calibración, ángulos, límites y seguridad) | 2 servos DS3225 para la muñeca diferencial | Botones PARADA, HOME y CAL con sus LEDs en el guante |
| Botones del guante y tensión de su batería | PCA9685 (16 canales PWM a 50 Hz) | LEDs de estado del guante | Indicador de carga de la batería |
| Tensión de los servos (GPIO 34) | Enlace inalámbrico ESP-NOW | | |
| Dos cámaras con MediaPipe (control alternativo, opcional) | PC con Python, OpenCV y MediaPipe | | |
 
```mermaid
flowchart LR
    subgraph G["GUANTE · ESP32-C3 SuperMini"]
        F["8 sensores flex"] --> MX["2 × CD74HC4067"]
        P["10 potenciómetros RV09"] --> MX
        MX --> ADS["ADS1115 · I²C"]
        BAT["Batería LiPo 1000 mAh"] --> ADS
        ADS --> C3["ESP32-C3"]
        BT["Botones PARADA · HOME · CAL"] --> C3
    end
    subgraph M["MANO · NodeMCU ESP32"]
        E32["ESP32"] -- "I²C" --> PCA["PCA9685"]
        PCA --> SV["15 servos<br/>12 MG92B · 1 MG90S · 2 DS3225"]
        SV --> T["Tendones → dedos<br/>Diferencial → muñeca"]
        VS["Sensor de tensión"] --> E32
    end
    C3 -- "ESP-NOW · 25 paquetes/s" --> E32
    E32 -. "Fase de calibración" .-> C3
    PC["PC + 2 cámaras<br/>MediaPipe (opcional)"] -. "USB serie" .-> E32
    WEB["Interfaz web"] <-.-> E32
```
 
<p align="right"><a href="#top">↑ Volver arriba</a></p>
 
---
 
<a id="instrucciones"></a>
## Instrucciones de uso
 
### Requisitos previos
- **Software:** Visual Studio Code con la extensión PlatformIO (o Arduino IDE con el núcleo esp32).
- **Librerías:** Adafruit ADS1X15 (guante) y Adafruit PWM Servo Driver Library (mano). PlatformIO las instala solo a partir del `platformio.ini` de cada proyecto.
- **Hardware:** mano robótica con su fuente de 5 V / 20 A, guante de control con la batería cargada y cable USB-C para programar y cargar.
- **Control por cámara (opcional):** PC con Python 3.13, OpenCV, MediaPipe y dos cámaras USB (preferentemente con capturadora de video).
 
### Instalación / Puesta en marcha
1. **Clonar el repositorio**
   ```bash
   git clone https://github.com/ThomasG-29/2026_2C_PF_GenesysRoboticHand_Galindrez-Grassi.git
   ```
2. **Abrir el código:** en VS Code, abrir `Códigos/Codigos.code-workspace`, que contiene los dos proyectos.
3. **Cargar el firmware del guante:** conectar el ESP32-C3 por USB y subir el proyecto `5. Guante - ESP32-C3(Transmisor)` (entorno `guante_c3`).
4. **Cargar el firmware de la mano:** conectar el ESP32 por USB y subir el proyecto `5. Mano - ESP32(Receptor)` (entorno `mano_esp32`).
5. **Validar funcionamiento:** cargar el guante si el indicador está bajo, apoyar la mano robótica sobre una superficie estable y enchufar su fuente (la mano va a HOME y espera al guante). Encender el guante con la mano estirada, los dedos juntos y la muñeca derecha, calibrar si es un usuario nuevo y verificar que la mano copia los movimientos.
 
> [!NOTE]
> El archivo `paquete.h` tiene que ser idéntico en los dos proyectos. Si se modifica en uno, hay que copiarlo al otro y volver a cargar ambos.
 
### Uso
- **Modo normal:** con el guante calibrado, la mano copia los movimientos del operador. Los botones del guante son:
 
  | Botón | Tipo | Función | LED |
  |---|---|---|---|
  | PARADA | Con retención | La mano queda quieta donde está hasta soltar el botón | Parpadea mientras está activa |
  | HOME | Pulsador | La mano va a HOME y se queda ahí; otro toque vuelve a seguir al guante | Fijo mientras está en HOME |
  | CAL | Pulsador | Inicia la calibración | Indica la fase de calibración |
 
- **Calibración:** se hace una vez por usuario y queda guardada aunque se apague el equipo. Se inicia con el botón CAL o desde la interfaz web, y hay que copiar las posturas indicadas:
  1. Mano abierta, dedos juntos, muñeca derecha y quieta (LED con parpadeo lento).
  2. Cerrar la mano y mover la muñeca hacia adelante, hacia el meñique y hacia el pulgar (parpadeo rápido).
  3. Abrir y separar los dedos (doble parpadeo).
 
  Al terminar, el LED queda fijo 2 s y se apaga.
- **Apagado:** apretar HOME y esperar a que la mano quede abierta, apagar el guante y desenchufar la fuente de la mano.
- **Control por cámara (opcional):** conectar dos cámaras a la PC ubicadas a 90° entre sí, ejecutar el programa de PC y comprobar que ambas tengan imagen y estén sincronizadas. Luego elegir el modo "Remoto cámaras" en la interfaz web, desde donde se puede calibrar (4 poses), ir a HOME, activar la parada, pausar, iniciar y salir del modo.
 
> [!WARNING]
> - No acercar los dedos a las articulaciones de la mano robótica mientras está encendida.
> - No forzar a mano los dedos ni la muñeca del robot: los servos y los tendones pueden dañarse.
> - No sostener objetos de más de 2 kg, ni objetos calientes o cortantes.
> - Ante cualquier movimiento inesperado, apretar el botón de PARADA del guante.
> - Desconectar la fuente antes de abrir el antebrazo.
 
<details>
<summary><b>Troubleshooting (clic para desplegar)</b></summary>
<br>
 
| Problema | Causa probable | Solución |
|---|---|---|
| La mano no se mueve y queda en HOME | El guante está apagado, sin señal o sin calibrar | Encender el guante, acercarlo a la mano o calibrar |
| La mano vuelve sola a HOME y no sigue | Batería del guante baja (bloqueo hasta cargar por encima de 3,9 V) | Cargar el guante |
| La mano abre y deja de seguir | Tensión de los servos baja | Revisar la fuente y sus conexiones; rearmar con el botón HOME |
| Un dedo se mueve poco o al revés | Calibración desactualizada o sensor desplazado | Recalibrar; si persiste, revisar el sensor del guante |
| Un dedo no se mueve | Tendón cortado o servo dañado | Revisar el antebrazo con la fuente desconectada |
 
</details>
 
<p align="right"><a href="#top">↑ Volver arriba</a></p>
 
---
 
<a id="tecnologias"></a>
## Tecnologías utilizadas
 
<div align="center">
 
<table>
<tr>
<td><b>Microcontroladores</b></td>
<td><img src="https://img.shields.io/badge/ESP32-E7352C?style=for-the-badge&logo=espressif&logoColor=white" alt="ESP32"> <img src="https://img.shields.io/badge/ESP32--C3-E7352C?style=for-the-badge&logo=espressif&logoColor=white" alt="ESP32-C3"></td>
</tr>
<tr>
<td><b>Comunicación</b></td>
<td><img src="https://img.shields.io/badge/ESP--NOW-Radio-5C2D91?style=for-the-badge" alt="ESP-NOW"></td>
</tr>
<tr>
<td><b>Programación</b></td>
<td><img src="https://img.shields.io/badge/C++-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++"> <img src="https://img.shields.io/badge/Python-3776AB?style=for-the-badge&logo=python&logoColor=white" alt="Python"></td>
</tr>
<tr>
<td><b>Entorno de desarrollo</b></td>
<td><img src="https://img.shields.io/badge/PlatformIO-F5822A?style=for-the-badge&logo=platformio&logoColor=white" alt="PlatformIO"> <img src="https://img.shields.io/badge/Arduino_IDE-00878F?style=for-the-badge&logo=arduino&logoColor=white" alt="Arduino IDE"></td>
</tr>
<tr>
<td><b>Visión artificial</b></td>
<td><img src="https://img.shields.io/badge/OpenCV-5C3EE8?style=for-the-badge&logo=opencv&logoColor=white" alt="OpenCV"> <img src="https://img.shields.io/badge/MediaPipe-0097A7?style=for-the-badge" alt="MediaPipe"></td>
</tr>
<tr>
<td><b>Electrónica</b></td>
<td><img src="https://img.shields.io/badge/PCA9685-PWM-444444?style=for-the-badge" alt="PCA9685"> <img src="https://img.shields.io/badge/ADS1115-ADC_16_bits-444444?style=for-the-badge" alt="ADS1115"> <img src="https://img.shields.io/badge/Fritzing-CD2F2F?style=for-the-badge" alt="Fritzing"></td>
</tr>
<tr>
<td><b>Diseño y fabricación</b></td>
<td><img src="https://img.shields.io/badge/Autodesk_Inventor-2026-0696D7?style=for-the-badge" alt="Autodesk Inventor"> <img src="https://img.shields.io/badge/Impresión_3D-Bambu_Lab_P1S-00AE42?style=for-the-badge" alt="Impresión 3D"></td>
</tr>
<tr>
<td><b>Gestión</b></td>
<td><img src="https://img.shields.io/badge/GitHub-181717?style=for-the-badge&logo=github&logoColor=white" alt="GitHub"> <img src="https://img.shields.io/badge/ClickUp-7B68EE?style=for-the-badge&logo=clickup&logoColor=white" alt="ClickUp"></td>
</tr>
</table>
 
</div>
 
<p align="right"><a href="#top">↑ Volver arriba</a></p>
 
---
 
<a id="componentes"></a>
## Listado de componentes y costos
 
| Componente | Cantidad | Modelo / Especificación | Función |
|---|:---:|---|---|
| Microcontrolador de la mano | 1 | NodeMCU ESP32 38 pines, USB-C | Recibe los datos y controla los servos |
| Microcontrolador del guante | 1 | ESP32-C3 SuperMini | Lee los sensores y transmite por ESP-NOW |
| Controlador de servos | 1 | PCA9685, 16 canales, I²C | Genera el PWM de los 15 servos |
| Servomotores de dedos | 12 | TowerPro MG92B (3,1 kg·cm) | Flexión y abducción de los dedos |
| Servomotor de apertura del pulgar | 1 | TowerPro MG90S | Abducción del pulgar |
| Servomotores de muñeca | 2 | DSservo DS3225 (24,5 kg·cm) | Muñeca diferencial de 2 GDL |
| Sensores flex | 8 | Flex 2,2" (se compraron 10, con repuestos) | Flexión de dedos y muñeca |
| Potenciómetros | 10 | RV09, 10 kΩ lineal | Abducción y flexión del nudillo |
| Multiplexores | 2 | CD74HC4067, 16 canales | Lectura de las 18 señales del guante |
| Conversor analógico-digital | 1 | ADS1115, 16 bits, I²C | Digitaliza los sensores y la batería |
| Batería | 1 | LiPo 3,7 V, 1000 mAh | Alimentación del guante |
| Cargador | 1 | TP4056 con elevador a 5 V | Carga de la batería y alimentación del guante |
| Indicador de carga | 1 | Módulo indicador de batería de litio | Nivel de batería del guante |
| Fuente de alimentación | 1 | Vapex FM-5-20A, 5 V / 20 A / 100 W | Alimentación de la mano |
| Sensor de tensión | 1 | Módulo 0–25 V DC | Monitoreo de la tensión de los servos |
| Capacitores electrolíticos | 5 | 2200 µF / 16 V | Banco de filtrado (PCA9685 y ESP32) |
| Capacitores cerámicos | 3 | 100 nF | Filtrado de ruido de alta frecuencia |
| Diodo Schottky | 1 | 1N5819 | Protección entre la fuente y el USB |
| Resistencias | 1 pack | 1/4 W, metal film (10 kΩ y 1 kΩ) | Divisores de flex y batería, LEDs |
| Botones | 3 | 10 mm (1 con retención y 2 pulsadores) | Parada, HOME y calibración |
| LEDs | 3 | 5 mm | Indicación de estado en el guante |
| Cable Dupont | 1 m | Cable plano de 40 conductores, paso 2,54 mm | Interconexión de sensores y módulos |
| Rodamientos | 45 | MR106ZZ (6 × 10 × 3 mm) | Articulaciones de las falanges |
| Resortes de tracción | 10 | Resortécnica F17 (4,5 × 36 mm) | Retorno (apertura) de las falanges |
| Hilo multifilamento | 1 | 0,35 mm, 44,5 kg de rotura | Tendones |
| Tubo de PTFE | 3 m | Ø ext. 1,7 mm / Ø int. 1 mm | Conductos de los tendones |
| Tornillos | 100 | M3 × 10 mm | Ensamble y anclaje de los hilos en las poleas |
| Filamento estructural | 2 kg | ABS Print A Lot | Falanges, palma, antebrazo, poleas y carcasa |
| Filamento flexible | 0,5 kg | TPS Sensaflex Print A Lot | Grips de agarre |
| Guante | 1 | Talle 8 | Soporte de los sensores |
| Abrojo (velcro) | 2 m | — | Fijación de los sensores al guante |
| Placa experimental | 1 | PE-44 | Montaje de la electrónica |
 
### Costos
 
| Concepto | Estimado inicial | Real | Desvío |
|---|:---:|:---:|:---:|
| Materiales del prototipo | ARS 750.000 (USD 500) | **ARS 1.029.562 (≈ USD 686)** | + ARS 279.562 (+37 %) |
 
El desvío se debe principalmente a que se priorizó recibir los materiales a tiempo para cada entrega por sobre conseguirlos al menor precio, al reemplazo de componentes dañados en las pruebas (un multiplexor y algunos sensores flex) y al cambio de los servos MG90S por MG92B, de mayor torque. La mayoría de los componentes se compró por MercadoLibre, con plazos de 2 a 4 días (15 días para los servos de muñeca y los sensores flex).
 
Como orden de magnitud, el costo del prototipo sumando la ingeniería (707 h × USD 12/h ≈ USD 8.500) y un 10 % de fabricación y reimpresiones es de **≈ USD 10.100** (tipo de cambio: ARS 1.500 = USD 1).
 
> [!NOTE]
> El detalle con precios, proveedores y plazos de entrega está en [`Documentación/Lista de materiales.xlsx`](Documentación/Lista%20de%20materiales.xlsx).
 
<p align="right"><a href="#top">↑ Volver arriba</a></p>
 
---
 
<a id="planificacion"></a>
## Planificación
 
El proyecto se organizó en un diagrama de Gantt de **52 tareas y subtareas**, cada una con su responsable, estado, avance, fechas y horas estimadas y reales. Thomas Galindrez lideró el diseño mecánico y la fabricación, y Mayra Grassi la electrónica, el guante, la comunicación y la calibración. La gestión y la integración final se hicieron en conjunto.
 
| Etapa | Período | Contenido principal |
|---|:---:|---|
| Gestión y documentación | 11/08 – 08/09 | Lista de materiales, costos, propuestas inicial y final, alcance y repositorio |
| Diseño mecánico | 11/08 – 10/12 | Escaneo de la mano, mecanismo de falanges, pulgar y muñeca, actuadores, impresión y armado |
| Desarrollo electrónico y guante | 26/08 – 15/11 | Pruebas de servos y flex, conexionados, placas, potenciómetros, carcasa, botones y batería |
| Integración y pruebas | 21/09 – 15/11 | Comunicación inalámbrica, sensor–servo, calibración y pruebas de la mano con el guante |
 
**Hitos de entrega**
 
| Hito | Fecha | Estado |
|---|:---:|:---:|
| Propuesta inicial | 24/08/2026 | ✅ |
| Propuesta final y diagrama de Gantt | 03/09/2026 | ✅ |
| Primera entrega: motores con driver y versión estable del software + código en GitHub | 28/09/2026 | ✅ |
| Segunda entrega: más del 60 % de las funcionalidades comprometidas + código en GitHub | 26/10/2026 | ✅ |
| Entrega final del proyecto con código fuente en GitHub | 16/11/2026 | ✅ |
 
**Horas estimadas y reales**
 
| Área | Estimadas [h] | Reales [h] | Desvío |
|---|:---:|:---:|:---:|
| Diseño mecánico | 213,0 | 501,1 | +135 % |
| Electrónica y guante | 127,5 | 175,0 | +37 % |
| Integración y pruebas | 20,0 | 18,1 | −10 % |
| Gestión y documentación | 11,5 | 13,0 | +13 % |
| **Total** | **372,0** | **707,1** | **+90 %** |
 
El mayor desvío estuvo en el diseño mecánico: la definición del mecanismo debía cerrar el 04/10 y siguió hasta diciembre por el problema de acople entre falanges y el rediseño de F3 y de la F4 del pulgar. Parte de la diferencia también corresponde a funciones agregadas fuera del alcance (abducción, calibración guiada, protecciones, grips y control por cámara).
 
> [!NOTE]
> El diagrama completo está en [`Documentación/Diagrama_Gantt-Mano_humanoide_robotica.xlsx`](Documentación/Diagrama_Gantt-Mano_humanoide_robotica.xlsx).
 
<p align="right"><a href="#top">↑ Volver arriba</a></p>
 
---
 
<a id="esquematicos"></a>
## Esquemáticos / Planos
 
<div align="center">
 
**Circuito del guante (transmisor)**
 
<img src="Conexionados/Circuito_guante.png" alt="Diagrama de conexionado del guante" width="750">
 
<br><br>
 
**Circuito de la mano robótica (receptor)**
 
<img src="Conexionados/Circuito_mano_robot_.png" alt="Diagrama de conexionado de la mano robótica" width="750">
 
</div>
 
- Archivos editables de Fritzing → [`Conexionados/Circuito_guante.fzz`](Conexionados/Circuito_guante.fzz) y [`Conexionados/Circuito_mano_robot.fzz`](Conexionados/Circuito_mano_robot.fzz) (las partes usadas están en [`Conexionados/FRITZING`](Conexionados/FRITZING))
- Planos mecánicos de ensamble → [`Planos/Planos ensamble Genesys.pdf`](Planos/Planos%20ensamble%20Genesys.pdf)
- Hojas de datos de todos los componentes → carpeta [`Datasheets`](Datasheets)
 
<p align="right"><a href="#top">↑ Volver arriba</a></p>
 
---
 
<a id="multimedia"></a>
## Fotos / Videos
 
<div align="center">
 
<img src="Multimedia/Mano%20y%20guante.jpg" alt="Mano robótica Genesys y guante de control" width="700">
 
</div>
 
Las fotos y los videos del prototipo, incluidos los ensayos de agarre controlados con el guante, están en la carpeta [`Multimedia`](Multimedia).
 
<p align="right"><a href="#top">↑ Volver arriba</a></p>
 
---
 
<a id="mejoras"></a>
## Mejoras futuras
 
| Mejora | Qué aporta |
|---|---|
| Realimentación de fuerza (háptica) | El operador siente cuándo la mano toca y aprieta un objeto |
| Control de fuerza de agarre | Sostener objetos frágiles sin aplastarlos |
| Rotación de muñeca (pronosupinación) | Un tercer grado de libertad de muñeca (queda libre el canal 15 del PCA9685) |
| Abducción de medio y anular | Movimiento lateral completo de los dedos |
| Acople a robots industriales | Usar la mano como herramienta de un brazo (por ejemplo, brida ISO 9409) |
| Cámara en la mano y mayor alcance de radio | Operar sin línea de vista y desde otra sala |
| Circuito impreso propio | Menos cableado, más confiabilidad y menor tamaño |
| Sensores inerciales en el guante | Medir la orientación absoluta de la mano y la muñeca |
 
<p align="right"><a href="#top">↑ Volver arriba</a></p>
 
---
 
<a id="estructura"></a>
## Estructura del repositorio
 
```
├── Códigos/
│   ├── 5. Guante - ESP32-C3(Transmisor)/   Firmware del guante (PlatformIO)
│   ├── 5. Mano - ESP32(Receptor)/          Firmware de la mano (PlatformIO)
│   └── Codigos.code-workspace              Workspace de VS Code con los dos proyectos
├── Conexionados/                           Esquemas de Fritzing (.fzz y .png) y partes usadas
├── Datasheets/                             Hojas de datos de los componentes
├── Documentación/                          Informe técnico, brief, propuestas, Gantt, lista de materiales,
│                                           calibraciones y fuentes
├── Multimedia/                             Fotos y videos del prototipo
├── Planos/                                 Planos mecánicos de ensamble
└── README.md
```
 
| Documento | Ubicación |
|---|---|
| Informe técnico | [`Documentación/Informe Técnico - Genesys Robotic Hand.docx`](Documentación/Informe%20T%C3%A9cnico%20-%20Genesys%20Robotic%20Hand.docx) |
| Brief | [`Documentación/Brief - Genesys Robotic Hand.pdf`](Documentación/Brief%20-%20Genesys%20Robotic%20Hand.pdf) |
| Propuesta inicial y final | [`Documentación/Alcance y objetivos`](Documentación/Alcance%20y%20objetivos) |
| Diagrama de Gantt | [`Documentación/Diagrama_Gantt-Mano_humanoide_robotica.xlsx`](Documentación/Diagrama_Gantt-Mano_humanoide_robotica.xlsx) |
| Lista de materiales y costos | [`Documentación/Lista de materiales.xlsx`](Documentación/Lista%20de%20materiales.xlsx) |
| Calibraciones | [`Documentación/Calibraciones`](Documentación/Calibraciones) |
 
<p align="right"><a href="#top">↑ Volver arriba</a></p>
 
---
 
<a id="autores"></a>
## Autores
 
<div align="center">
 
<table>
<tr>
<td align="center" width="280">
<b>GRASSI, Mayra Anabel</b><br>
DNI: 40.975.325<br>
Mail: mayragrassi.98@gmail.com<br>
<sub>Electrónica, guante de control, comunicación y calibración</sub>
</td>
<td align="center" width="280">
<b>GALINDREZ, Thomas Agustin</b><br>
DNI: 43.320.779<br>
Mail: thomasagus29@gmail.com<br>
<sub>Diseño mecánico: dedos, tendones, muñeca y antebrazo</sub>
</td>
</tr>
</table>
 
</div>
 
 
---
 
<div align="center">
 
**Genesys** · Proyecto Final de Ingeniería Mecatrónica<br>
<sub>Universidad Nacional de Lomas de Zamora · Facultad de Ingeniería · 2026</sub>
 
</div>
 
