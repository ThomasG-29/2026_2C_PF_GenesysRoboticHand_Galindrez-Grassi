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

1. [Introducción / Objetivo](#introduccion)
2. [Brief](#brief)
3. [Descripción técnica](#descripcion-tecnica)
4. [Arquitectura del sistema](#arquitectura)
5. [Instrucciones de uso](#instrucciones)
6. [Tecnologías utilizadas](#tecnologias)
7. [Componentes y costos](#componentes)
8. [Planificación](#planificacion)
9. [Esquemáticos / Planos](#esquematicos)
10. [Fotos / Videos](#multimedia)
11. [Mejoras futuras](#mejoras)
12. [Estructura del repositorio](#estructura)
13. [Autores](#autores)

---

<a id="introduccion"></a>
## Introducción / Objetivo

El proyecto se enfoca en el diseño y materialización de una mano robótica que se acerque lo mejor posible a una mano anatómica humana, manejada de forma remota mediante un guante.

**Objetivo general:** diseñar, construir y poner en funcionamiento un prototipo de mano robótica antropomórfica de cinco dedos y muñeca, accionada por tendones, que copie en tiempo real los movimientos de un operador medidos con un guante sensorizado y transmitidos de forma inalámbrica.

> [!NOTE]
> Está orientado a trabajos en **entornos peligrosos o difíciles de acceder** donde la habilidad manual de una persona sea importante.

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="brief"></a>
## Brief

**Genesys** es una mano robótica con forma humana que copia, **en tiempo real**, los movimientos de la mano de una persona. El operador usa un guante con sensores en los dedos y la muñeca, que **transmite** los movimientos por radio; la mano los **recibe** y los reproduce.

El objetivo es **agarrar y mover objetos a distancia**, en lugares peligrosos o inaccesibles para una persona:

| Radiación | Gases tóxicos | Temperaturas extremas | Espacios confinados |
|:---:|:---:|:---:|:---:|
| Reactores nucleares y sectores con radiación | Ambientes con gases tóxicos | Temperaturas muy bajas o muy elevadas | Sectores donde peligre la salud o la vida |

> [!TIP]
> La idea central es que manejar el robot sea **tan natural como mover la propia mano**, sin botones ni comandos que aprender.

### Funcionamiento

1. **La persona mueve la mano.** Los sensores del guante miden cuánto se cierra cada dedo y hacia qué lado se mueve, y una caja en la muñeca, con circuito y batería propios, junta esa información.
2. **El guante envía la orden** por radio a la mano, en una fracción de segundo, sin cables ni internet.
3. **La mano copia el gesto.** En el antebrazo hay 15 servomotores que tiran de los dedos mediante hilos, como los músculos y tendones de una mano humana.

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
> **Botones de seguridad en el guante:** parada de emergencia (detiene el robot al instante), HOME (vuelve a la posición inicial) y calibración (ajusta el guante a cada usuario).

### Alcance

<table>
<tr>
<th width="60%">Incluye</th>
<th width="40%">No incluye</th>
</tr>
<tr>
<td valign="top">

- Cada dedo con 2 GDL (falange 1 y falange 3), en los 5 dedos.
- Muñeca con 2 GDL.
- Control individual de cada actuador y secuencias preprogramadas (HOME y barridos de prueba).
- Guante sensorizado, ergonómico y con calibración por usuario.

**Agregados:** abducción de índice, meñique y pulgar · botones de parada, HOME y calibración · monitoreo de batería · control por cámaras · interfaz web generada por el guante.

</td>
<td valign="top">

- Alimentación de la mano por batería.
- Dispositivo de traslación de la mano.
- Cámara para ver el sector.
- Acople a robots industriales (mejora futura).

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

La mano es **antropomórfica y accionada por tendones**: los servos están en el antebrazo y tiran de hilos que recorren cada dedo. Las falanges se nombran desde la punta (**F1** distal, **F2** media, **F3** proximal y **F4** base, que gira para la abducción). F1 y F2 se mueven juntas con un solo motor.

| Dedo | F1 (cierre F1–F2) | F3 (nudillo) | F4 (abducción) | GDL |
|---|:---:|:---:|:---:|:---:|
| Pulgar | MG92B | MG92B | MG90S | 3 |
| Índice | MG92B | MG92B | MG92B | 3 |
| Medio / Anular | MG92B | MG92B | — | 2 + 2 |
| Meñique | MG92B | MG92B | MG92B | 3 |
| Muñeca | 2 × DS3225 en diferencial | | | 2 |
| **Total** | | | | **15** |

- **Tendones:** hilo multifilamento de 0,35 mm (44,5 kg de rotura) en conductos de PTFE, con un hilo de cierre y uno de apertura con resorte por articulación. Poleas de 9 mm de radio y articulaciones sobre rodamientos MR106ZZ.
- **Acople entre falanges:** en la primera versión, al flexionar F3 se estiraban los hilos de F1. Se rediseñaron F3 y la F4 del pulgar para que los hilos pasen por el eje neutro, y así cada servo dispone de su rango completo.
- **Muñeca diferencial:** dos DS3225 con engranajes cónicos y correas GT2 comparten la carga (flexión de 70° a 110° y lateral de 76° a 120°).
- **Fabricación:** piezas en ABS impresas en una Bambu Lab P1S y grips de agarre en TPS flexible. Modelado en Autodesk Inventor 2026.

### Diseño electrónico

- **Guante (transmisor):** ESP32-C3 SuperMini que lee 8 sensores flex y 10 potenciómetros con dos multiplexores CD74HC4067 y un ADS1115 de 16 bits. Batería LiPo de 1000 mAh con TP4056 y elevador a 5 V.
- **Mano (receptor):** NodeMCU ESP32 que mueve los 15 servos con un PCA9685 por I²C. Fuente de 5 V / 20 A, banco de capacitores de 8800 µF, diodo 1N5819 para usar el USB a la vez y sensor de tensión en el GPIO 34.

<details>
<summary><b>Conexiones del guante y canales del PCA9685</b></summary>
<br>

| Función (guante) | Conexión |
|---|---|
| I²C del ADS1115 (0x48) | SDA GPIO 8 · SCL GPIO 9 |
| Selección de los multiplexores | S0 GPIO 10 · S1 GPIO 2 · S2 GPIO 3 · S3 GPIO 4 |
| Multiplexor 1 / multiplexor 2 / batería | A0 / A1 / A2 del ADS1115 |
| Botón y LED de parada · HOME · CAL | GPIO 5 y 0 · GPIO 7 y 6 · GPIO 21 y 20 |

| Canal | Articulación | Servo | Mín–Máx | HOME |
|:---:|---|:---:|:---:|:---:|
| 0 · 1 · 2 | Índice: nudillo · F1 · abducción | MG92B | 0–90 · 0–160 · 0–90 | 0 · 0 · 90 |
| 3 · 4 · 5 | Pulgar: nudillo · F1 · apertura | MG92B · MG92B · MG90S | 30–115 · 0–140 · 15–95 | 30 · 0 · 15 |
| 6 · 7 | Medio: nudillo · F1 | MG92B | 0–90 · 0–140 | 0 |
| 8 · 9 | Anular: nudillo · F1 | MG92B | 0–85 · 0–130 | 0 |
| 10 · 11 · 12 | Meñique: nudillo · F1 · abducción | MG92B | 0–90 · 0–130 · 90–150 | 0 · 0 · 90 |
| 13 · 14 | Muñeca: servo A · servo B | DS3225 | 70–120 | 90 |
| 15 | Libre | — | — | — |

</details>

### Programas

- **Guante:** cada 40 ms lee los sensores, la batería y los botones, y los envía por ESP-NOW sin procesar. También crea la red Wi-Fi de la interfaz web.
- **Mano:** guarda la calibración de cada usuario, convierte cada lectura en el ángulo de su servo, limita el rango y la velocidad (250°/s) y maneja HOME, parada y protecciones. Incluye el modo cámara.
- **PC (opcional):** programa en Python con OpenCV y MediaPipe que sigue la mano del usuario con una o dos cámaras y envía los ángulos a la mano por USB.
- **Interfaz web:** la genera el guante. Permite usar PARADA, HOME y CAL, elegir el modo **GUANTE** o **CÁMARA** sin regrabar nada y ver la batería, la tensión de los servos, la comunicación y los sensores.

**Protecciones:** sin señal durante 500 ms, la mano va a HOME. Con la batería del guante por debajo de 3,40 V, va a HOME hasta que se cargue. Si la tensión de los servos baja de 4,1 V, va a HOME, y por debajo de 3,9 V se sueltan los servos.

### Cálculos y resultados

| Indicador | Valor |
|---|---|
| Tensión máxima en un tendón | ≈ 33,8 N (coeficiente de seguridad del hilo ≈ 12,9) |
| Carga máxima estimada | ≈ 1,5 kg (muñeca con coeficiente de seguridad 2) |
| Consumo de la mano en el peor caso | ≈ 16,3 A, dentro de los 20 A de la fuente |
| Latencia guante → mano | 150 ms (± 35 ms) |
| Entrega de paquetes / alcance | 100 % · 5 m |
| Autonomía del guante | 4,5 h (carga completa en 3 h 30 min) |
| Objetos sostenidos | Pinza, pelacables, botella y rollo de tanza |

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="arquitectura"></a>
## Arquitectura del sistema

**El guante mide y transmite, la mano recibe y actúa.** El modo se elige desde la interfaz web: en **GUANTE**, los movimientos llegan por ESP-NOW (25 paquetes/s); en **CÁMARA**, los manda una PC por USB.

```mermaid
flowchart LR
    subgraph G["GUANTE · ESP32-C3"]
        F["8 flex + 10 potenciómetros"] --> MX["2 × CD74HC4067"] --> ADS["ADS1115"] --> C3["ESP32-C3"]
        BT["Botones PARADA · HOME · CAL"] --> C3
    end
    subgraph M["MANO · ESP32"]
        E32["ESP32"] --> PCA["PCA9685"] --> SV["15 servos"] --> T["Dedos y muñeca"]
    end
    C3 -- "ESP-NOW" --> E32
    E32 -. "Estado" .-> C3
    PC["PC + cámaras<br/>(modo CÁMARA)"] -. "USB" .-> E32
    WEB["Interfaz web"] <-. "Wi-Fi del guante" .-> C3
```

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="instrucciones"></a>
## Instrucciones de uso

### Instalación
1. Clonar el repositorio:
   ```bash
   git clone https://github.com/ThomasG-29/2026_2C_PF_GenesysRoboticHand_Galindrez-Grassi.git
   ```
2. Abrir `Códigos/Codigos.code-workspace` en VS Code con PlatformIO (instala solo las librerías).
3. Subir `5. Guante - ESP32-C3(Transmisor)` al ESP32-C3 y `5. Mano - ESP32(Receptor)` al ESP32. Ambos comparten `paquete.h`, que debe ser idéntico.

### Uso
1. Enchufar la fuente de la mano: va a HOME y espera al guante.
2. Encender el guante con la mano estirada, los dedos juntos y la muñeca derecha.
3. Si es un usuario nuevo, apretar **CAL**, confirmar y seguir las posturas (61 s). Si la mano no sigue al guante, apretar HOME dos veces para tomar el cero.
4. Para apagar: HOME, apagar el guante y desenchufar la fuente.

| Botón | Función |
|---|---|
| PARADA (con retención) | La mano queda quieta hasta soltar el botón |
| HOME | La mano va a HOME; otro toque vuelve a seguir al guante |
| CAL | Inicia la calibración |

**Interfaz web:** conectarse a la red Wi-Fi **Genesys-RoboticHand** (contraseña `genesys2026`) y entrar a **http://192.168.4.1**.

<details>
<summary><b>Control por cámara (opcional)</b></summary>
<br>

1. La primera vez, ejecutar `Instalador Control por camara.bat` (en `Códigos/10. PC - Control_2_camaras`).
2. Conectar el USB de la mano a la PC (con el monitor serie cerrado) y elegir **CÁMARA** en la interfaz web.
3. Abrir `Control por camara.bat` y elegir la combinación de cámaras.
4. Apretar **ESPACIO** para activar los dedos y **M** para la muñeca. Otras teclas: **H** HOME, **X** servos sueltos, **C** calibrar, **Q** salir.

</details>

> [!CAUTION]
> No acercar los dedos a la mano encendida, no forzar sus articulaciones, no sostener objetos de más de 2 kg, calientes o cortantes, y desconectar la fuente antes de abrir el antebrazo. Ante cualquier movimiento inesperado, apretar PARADA.

<details>
<summary><b>Problemas frecuentes</b></summary>
<br>

| Problema | Solución |
|---|---|
| La mano queda en HOME y no se mueve | Encender el guante, acercarlo o calibrar |
| La mano vuelve sola a HOME | Batería del guante baja: cargarlo |
| La mano abre y deja de seguir | Tensión de servos baja: revisar la fuente y rearmar con HOME |
| Un dedo se mueve poco o al revés | Recalibrar o revisar el sensor del guante |
| No aparece la red Wi-Fi | Encender el guante y acercarse |
| No se mueve en modo cámara | Liberar HOME, apretar ESPACIO o elegir CÁMARA en la página |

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
## Componentes y costos

| Rubro | Componentes principales |
|---|---|
| Control | NodeMCU ESP32 (mano), ESP32-C3 SuperMini (guante), PCA9685 |
| Actuadores | 12 servos MG92B, 1 MG90S y 2 DS3225 |
| Sensado | 8 sensores flex de 2,2", 10 potenciómetros RV09, 2 multiplexores CD74HC4067, ADS1115 y sensor de tensión |
| Alimentación | Fuente Vapex 5 V / 20 A, batería LiPo de 1000 mAh, TP4056 con elevador e indicador de carga |
| Mecánica | 45 rodamientos MR106ZZ, 10 resortes F17, hilo de 0,35 mm, tubo de PTFE y tornillos M3 |
| Impresión 3D | 2 kg de ABS y 0,5 kg de TPS Sensaflex |

**Costo de materiales:** ARS 1.029.562 (≈ USD 686), contra ARS 750.000 (USD 500) estimados (+37 %). Con la ingeniería (707 h × USD 12/h), el prototipo ronda los **USD 10.100**. El detalle está en [`Documentación/Lista de materiales.xlsx`](Documentación/Lista%20de%20materiales.xlsx).

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="planificacion"></a>
## Planificación

El proyecto se organizó en un [diagrama de Gantt](Documentación/Diagrama_Gantt-Mano_humanoide_robotica.xlsx) de 52 tareas. Thomas Galindrez lideró el diseño mecánico y Mayra Grassi la electrónica, el guante y la comunicación. Todas las entregas se cumplieron en fecha.

| Área | Estimadas [h] | Reales [h] | Desvío |
|---|:---:|:---:|:---:|
| Diseño mecánico | 213,0 | 501,1 | +135 % |
| Electrónica y guante | 127,5 | 175,0 | +37 % |
| Integración y pruebas | 20,0 | 18,1 | −10 % |
| Gestión y documentación | 11,5 | 13,0 | +13 % |
| **Total** | **372,0** | **707,1** | **+90 %** |

El mayor desvío estuvo en la mecánica, por el rediseño de las falanges, y en las funciones agregadas fuera del alcance.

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

- Archivos de Fritzing → carpeta [`Conexionados`](Conexionados)
- Planos de ensamble e individuales → carpeta [`Planos`](Planos) (modelos 3D en [`Planos/STEP`](Planos/STEP))
- Hojas de datos → carpeta [`Datasheets`](Datasheets)

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="multimedia"></a>
## Fotos / Videos

<div align="center">

<img src="Multimedia/Mano%20y%20guante.jpg" alt="Mano robótica Genesys y guante de control" width="700">

</div>

Videos destacados: [mano y guante en sincronía](Multimedia/Mano%20y%20guante%20en%20sincron%C3%ADa.mp4) · [comando con grips](Multimedia/Comando%20de%20mano%20con%20grips.mp4) · [control por cámara](Multimedia/Prueba%20de%20control%20de%20c%C3%A1mara%20V1.mp4) · [armado](Multimedia/Genesys%20armando.mp4). El resto está en la carpeta [`Multimedia`](Multimedia).

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="mejoras"></a>
## Mejoras futuras

- Realimentación de fuerza (háptica) y control de la fuerza de agarre.
- Rotación de muñeca y abducción de medio y anular.
- Acople a robots industriales.
- Cámara en la mano y mayor alcance de radio.
- Circuito impreso propio y sensores inerciales en el guante.

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="estructura"></a>
## Estructura del repositorio

```
├── Códigos/          Programas del guante, de la mano y de la PC (control por cámara)
├── Conexionados/     Diagramas de Fritzing
├── Datasheets/       Hojas de datos
├── Documentación/    Informe técnico, brief, presentación, Gantt, costos y calibraciones
├── Multimedia/       Fotos y videos
├── Planos/           Planos y modelos STEP
└── README.md
```

Documentos principales: [Informe técnico](Documentación/Informe%20T%C3%A9cnico%20-%20Genesys%20Robotic%20Hand.pdf) · [Presentación](Documentación/Presentaci%C3%B3n%20-%20Genesys%20Robotic%20Hand.pdf) · [Brief](Documentación/Brief%20-%20Genesys%20Robotic%20Hand.pdf)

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
