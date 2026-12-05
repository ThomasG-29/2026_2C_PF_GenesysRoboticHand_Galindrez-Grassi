<div align="center">

<img src="https://github.com/JonatanBogadoUNLZ/PPS-Jonatan-Bogado/blob/9952aac097aca83a1aadfc26679fc7ec57369d82/LOGO%20AZUL%20HORIZONTAL%20-%20fondo%20transparente.png?raw=true" alt="Universidad Nacional de Lomas de Zamora — Facultad de Ingeniería" width="420">

<br>

**Universidad Nacional de Lomas de Zamora · Facultad de Ingeniería**

# Genesys
### Mano humanoide robótica de 15 grados de libertad controlada remotamente mediante un guante

<br>

<img src="https://img.shields.io/badge/ESP32-E7352C?style=for-the-badge&logo=espressif&logoColor=white" alt="ESP32">
<img src="https://img.shields.io/badge/Arduino_IDE-00878F?style=for-the-badge&logo=arduino&logoColor=white" alt="Arduino IDE">
<img src="https://img.shields.io/badge/C++-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++">
<img src="https://img.shields.io/badge/ESP--NOW-Radio-5C2D91?style=for-the-badge" alt="ESP-NOW">
<img src="https://img.shields.io/badge/Estado-En_desarrollo-F2C744?style=for-the-badge" alt="Estado: en desarrollo">

<br><br>

<table>
  <tr><td><b>Tipo</b></td><td>Proyecto Final (PF)</td></tr>
  <tr><td><b>Año / Cuatrimestre</b></td><td>2026 / 2C</td></tr>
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

</td>
<td valign="top">

7. [Listado de componentes](#componentes)
8. [Esquemáticos / Planos](#esquematicos)
9. [Fotos / Videos](#multimedia)
10. [Estructura del repositorio](#estructura)
11. [Autores](#autores)
12. [Licencia](#licencia)

</td>
</tr>
</table>

---

<a id="introduccion"></a>
## Introducción / Objetivo

El proyecto se enfoca en el diseño y materialización de una mano robótica que se acerque lo mejor posible a una mano anatómica humana, utilizando diferentes tipos de actuadores y combinando sistemas de múltiple índole para lograrlo, teniendo la posibilidad de manejar la misma mediante una mano humana de forma remota.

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
Dentro de la mano hay 15 pequeños servomotores que funcionan como músculos: tiran de los dedos mediante hilos resistentes para abrirlos o cerrarlos, igual que una mano humana con sus tendones y músculos.

```mermaid
flowchart LR
    U(["Mano del operador"]) --> S
    subgraph G["GUANTE"]
        S["Sensores en<br/>dedos y muñeca"] --> E1["ESP32<br/>transmisor"]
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
- Mecanismo de comando de cada dedo individual con 2 GDL cada uno (falange 1 y falange 3).
- Mecanismo de articulación de muñeca con 2 GDL.
- Software integrador para el control de los actuadores de manera individual.
- Secuencias preprogramadas de apertura-cierre acorde al software.
- Acople de la mano como herramienta de robots industriales.

**Dispositivo de comando**
- Control de los actuadores, copiando movimientos del usuario mediante un guante sensorizado.
- Colocación ergonómica adaptable a una mano humana.

</td>
<td valign="top">

- Mano robótica alimentada mediante batería.
- Dispositivo de traslación de la mano.
- Cámara para visualización del sector.

</td>
</tr>
</table>

### Demo rápida

<div align="center">

<!-- Reemplazar por el GIF o video de la demo, por ejemplo: <img src="MULTIMEDIA/demo.gif" width="500"> -->
**[Video / GIF: link o ruta en MULTIMEDIA]**

</div>

**Instrucciones express (2 minutos):**
1. [Paso 1]
2. [Paso 2]
3. [Paso 3]

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="descripcion-tecnica"></a>
## Descripción técnica

[Explicación técnica del funcionamiento, decisiones de diseño y consideraciones.]

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="arquitectura"></a>
## Arquitectura del sistema

| Entradas | Procesamiento / Control | Salidas | Interfaz |
|---|---|---|---|
| [Sensor 1] | [Microcontrolador / algoritmo / lógica] | [Actuador 1] | [Pantalla / dashboard / app / web] |
| [Sensor 2] | | [Actuador 2] | |

<div align="center">

<!-- (Opcional) Diagrama de bloques -->
<img src="PLANOS/diagrama_bloques.png" alt="Diagrama de bloques" width="700">

</div>

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="instrucciones"></a>
## Instrucciones de uso

### Requisitos previos
- [Software / IDE]
- [Drivers / librerías]
- [Hardware mínimo]

### Instalación / Puesta en marcha
1. **Clonar el repositorio**
   ```bash
   git clone [URL del repositorio]
   ```
2. **Instalar dependencias:** [librerías]
3. **Cargar firmware:** [guante y mano]
4. **Validar funcionamiento:** [prueba]

### Uso
- **Modo normal:** [cómo se usa]
- **Calibración:** [pasos]

> [!WARNING]
> **Notas:** [cuidados, recomendaciones]

<details>
<summary><b>Troubleshooting (clic para desplegar)</b></summary>
<br>

| Problema | Solución |
|---|---|
| [X] | [Y] |
| [X] | [Y] |

</details>

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="tecnologias"></a>
## Tecnologías utilizadas

| Área | Tecnología |
|---|---|
| **Robótica / Control** | [Arduino / ESP32 / Raspberry / etc.] |
| **Electrónica** | [sensores / drivers / etc.] |
| **Programación** | [C/C++ / Python / etc.] |
| **Plataformas / Tools** | [ROS / OpenCV / etc.] |
| **IA (si aplica)** | [modelo / técnica] |

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="componentes"></a>
## Listado de componentes

| Componente | Cantidad | Modelo / Especificación | Función |
|---|:---:|---|---|
| [Componente 1] | [1] | [Modelo] | [Función] |
| [Componente 2] | [2] | [Modelo] | [Función] |
| [Componente 3] | [1] | [Modelo] | [Función] |

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="esquematicos"></a>
## Esquemáticos / Planos

- [Plano/Esquemático 1] → `PLANOS/[archivo]`
- [Plano/Esquemático 2] → `PLANOS/[archivo]`

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="multimedia"></a>
## Fotos / Videos

<div align="center">

<!-- Reemplazar por las fotos reales, por ejemplo: <img src="MULTIMEDIA/foto1.jpg" width="45%"> -->
| Foto 1 | Foto 2 |
|:---:|:---:|
| `MULTIMEDIA/[archivo]` | `MULTIMEDIA/[archivo]` |

**Video demo:** `MULTIMEDIA/[archivo]` o [link]

</div>

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="estructura"></a>
## Estructura del repositorio

```
Genesys/
├── CODIGO/        Código fuente del proyecto
├── MULTIMEDIA/    Imágenes y videos
├── PLANOS/        Esquemáticos y diagramas
├── DATASHEET/     Hojas de datos y especificaciones
├── INFORMES/      Informes, Gantt, manuales, PDFs
└── README.md
```

<p align="right"><a href="#top">↑ Volver arriba</a></p>

---

<a id="autores"></a>
## Autores

<table>
<tr>
<td align="center" width="280">
<b>GRASSI, Mayra Anabel</b><br>
Legajo: 40975325<br>
<sub>[mail / LinkedIn]</sub>
</td>
<td align="center" width="280">
<b>GALINDREZ, Thomas Agustin</b><br>
Legajo: 43320779<br>
<sub>[mail / LinkedIn]</sub>
</td>
</tr>
</table>

---

<a id="licencia"></a>
## Licencia

[Tipo de licencia, por ejemplo MIT. Ver archivo `LICENSE`.]

---

<div align="center">

**Genesys** · Proyecto Final de Ingeniería Mecatrónica<br>
<sub>Universidad Nacional de Lomas de Zamora · Facultad de Ingeniería · 2026</sub>

</div>

**[PPS | PF] — [Proyecto] — FI-UNLZ — [2026] [1C|2C] — [Apellido1, Apellido2]**
