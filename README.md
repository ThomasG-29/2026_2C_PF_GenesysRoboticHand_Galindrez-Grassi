<div align="center">
<img src="https://github.com/JonatanBogadoUNLZ/PPS-Jonatan-Bogado/blob/9952aac097aca83a1aadfc26679fc7ec57369d82/LOGO%20AZUL%20HORIZONTAL%20-%20fondo%20transparente.png?raw=true" alt="Universidad Nacional de Lomas de Zamora — Facultad de Ingeniería" width="420">
   
**Universidad Nacional de Lomas de Zamora · Facultad de Ingeniería**
<br>

# Genesys - Mano humanoide robótica
## Mano robótica de 15 grados de libertad controlada remotamente mediante un guante.

**Tipo:** Proyecto Final (PF)  
**Año / Cuatrimestre:** 2026 / 2C  
**Carrera:** Ingeniería Mecatrónica  
**Materia:** Proyecto en Ingeniería Mecatrónica  
**Docentes:** Ezequiel Blanca, Cristian Leandro Lukaszewicz y Juan Ignacio Szombach  
**Autor/es:** GRASSI, Mayra Anabel - 40975325 · GALINDREZ, Thomas Agustin - 43320779  

## Índice
 - [Introducción / Objetivo](#introducción-objetivo)
 - [Brief](#brief)
 - [Descripción técnica](#descripción-técnica)
 - [Arquitectura del sistema](#arquitectura-del-sistema)
 - [Instrucciones de uso](#instrucciones-de-uso)
 - [Tecnologías utilizadas](#tecnologías-utilizadas)
 - [Listado de componentes](#listado-de-componentes)
 - [Esquemáticos / Planos](#esquemáticos--planos)
 - [Fotos / Videos](#fotos--videos)
 - [Estructura del repositorio](#estructura-del-repositorio)
 - [Autor](#autor)
 - [Licencia](#licencia)

## Introducción / Objetivo

El proyecto se enfoca en el diseño y materialización de una mano robótica que se acerque lo mejor posible a una mano anatómica humana, utilizando diferentes tipos de actuadores y combinando sistemas de múltiple índole para lograrlo, teniendo la posibilidad de manejar la misma mediante una mano humana de forma remota. Este dispositivo en completo está orientado para poder realizar trabajos en entornos peligrosos o difíciles de acceder, en los cuales la habilidad manual de una persona sea importante, permitiendo entonces la conservación de esta. 

## Brief

**Descripción:**  
El proyecto Genesys consiste en el diseño y construcción de una mano robótica con forma humana que copia, en tiempo real, los movimientos de la mano de una persona. Estos movimientos se realizan mediante un guante con sensores en cada articulación de los dedos y muñeca, permitiendo que una persona, al colocarse el guante pueda mover su mano y la mano pueda imitar estos movimientos de manera remota y a distancia.
Para lograr esto, la mano y el guante tienen sus circuitos y programaciones independiente, pero se encuentran comunicados entre si, siendo el guante el que transmite los datos y la mano la que los recibe para luego traducirlos en los movimientos correspondientes.

**Finalidad:**  
El objetivo es poder agarrar y mover objetos a distancia, sin tener que estar físicamente al lado de ellos. La persona trabaja cómoda y segura con el guante puesto, y la mano robótica hace el trabajo donde haga falta.
Esto puede ser de utilidad por ejemplo en espacios confinados, en donde el acceso es peligroso, incómodo o inaccesible por el ser humano: en reactores nucleares, en donde haya que acceder a sectores con radiación, en cualquier sector donde se presenten gases tóxicos o temperaturas muy bajas o elevadas y cualquier sector donde las condiciones no sean las adecuadas y peligren la salud o vida misma de las personas. La idea central es que manejar el robot sea tan natural como mover la propia mano y que no haga falta aprender botones ni comandos.

**Funcionamiento:**  
1.	La persona mueve la mano. El guante tiene sensores a lo largo de cada dedo que detectan cuánto se cierra o abre y hacia que lado se mueve. Una pequeña caja en la muñeca, con su circuito y batería propia, junta esa información.
2.	El guante envía la orden. La caja manda los movimientos por radio a la mano robótica, en una fracción de segundo. No necesita internet ni cables entre ambos.
3.	La mano robótica copia el gesto. Dentro de la mano hay 15 pequeños servo motores que funcionan como músculos: tiran de los dedos mediante hilos resistentes para abrirlos o cerrarlos igual que una mano humana con sus tendones y músculos.
Por seguridad, el guante tiene botones propios: uno de parada de emergencia que detiene el robot al instante, uno para volver a la posición inicial y otro para ajustar el guante a la mano de cada usuario calibrando los movimientos de cada dedo que haga la persona.

### Alcance
**Incluye:**
Mano robótica:  
- Mecanismo de comando de cada dedo individual con 2 GDL cada uno. (Falange 1 y falange 3).
- Mecanismo de articulación de muñeca con 2 GDL. 
- Software integrador para el control de los actuadores de manera individual. 
- Secuencias pre-programadas de apertura-cierre acorde al software. 
- Acople de la mano como herramienta de robots industriales. 
Dispositivo de comando:  
- Control de los actuadores, copiando movimientos del usuario mediante un guante sensorizado. 
- Colocación ergonómica adaptable a una mano humana. 

**No incluye:**
- Mano robotica alimentada mediante batería
- Dispositivo de traslación de la mano
- Cámara para visualización del sector

### Estado del proyecto
- **Madurez:** [idea / prototipo / MVP / validado]
- **Qué funciona hoy:** [lista corta]
- **Próximos pasos:** [lista corta]

### Demo rápida
- **Video / GIF:** [link o ruta en MULTIMEDIA]
- **Instrucciones express (2 minutos):**
  1) [Paso 1]
  2) [Paso 2]
  3) [Paso 3]

---

## Descripción técnica
[Explicación técnica del funcionamiento, decisiones de diseño y consideraciones.]

---

## Arquitectura del sistema

**Entradas (sensores / señales):**
- [Sensor 1]
- [Sensor 2]

**Procesamiento / Control:**
- [Microcontrolador / PC / algoritmo / lógica]

**Salidas (actuadores / señales):**
- [Actuador 1]
- [Actuador 2]

**Interfaz (si aplica):**
- [Pantalla / dashboard / app / web]

> (Opcional) Insertar diagrama:
![Diagrama de bloques](PLANOS/diagrama_bloques.png)

---

## Instrucciones de uso

### Requisitos previos
- [Software / IDE]
- [Drivers / librerías]
- [Hardware mínimo]

### Instalación / Puesta en marcha
1) [Clonar / descargar]
2) [Instalar dependencias]
3) [Cargar firmware / ejecutar]
4) [Validar funcionamiento]

### Uso
- **Modo normal:** [cómo se usa]
- **Calibración (si aplica):** [pasos]
- **Notas:** [cuidados, recomendaciones]

### Troubleshooting (opcional)
- **Problema:** [X] → **Solución:** [Y]
- **Problema:** [X] → **Solución:** [Y]

---

## Tecnologías utilizadas
- **Robótica / Control:** [Arduino / ESP32 / Raspberry / etc.]
- **Electrónica:** [sensores / drivers / etc.]
- **Programación:** [C/C++ / Python / etc.]
- **Plataformas / Tools:** [ROS / OpenCV / etc.]
- **IA (si aplica):** [modelo / técnica]

---

## Listado de componentes

| Componente | Cantidad | Modelo / Especificación | Función |
|---|---:|---|---|
| [Componente 1] | [1] | [Modelo] | [Función] |
| [Componente 2] | [2] | [Modelo] | [Función] |
| [Componente 3] | [1] | [Modelo] | [Función] |

---

## Esquemáticos / Planos
- [Plano/Esquemático 1] → `PLANOS/[archivo]`
- [Plano/Esquemático 2] → `PLANOS/[archivo]`

---

## Fotos / Videos
- Foto 1 → `MULTIMEDIA/[archivo]`
- Foto 2 → `MULTIMEDIA/[archivo]`
- Video demo → `MULTIMEDIA/[archivo]` o [link]

---

## Estructura del repositorio
- `CODIGO/` — Código fuente del proyecto.
- `MULTIMEDIA/` — Imágenes y videos.
- `PLANOS/` — Esquemáticos y diagramas.
- `DATASHEET/` — Hojas de datos y especificaciones.
- `INFORMES/` — Informes, Gantt, manuales, PDFs.

---

## Autor
**[APELLIDO, Nombre]** — [Legajo]  
Contacto (opcional): [mail / LinkedIn]

---

## Licencia
[Definir según la cátedra: MIT / uso académico / etc.]

---

## About (descripción corta del repositorio)

Usar este texto (o similar) en el campo **About** de GitHub:

**[PPS | PF] — [Proyecto] — FI-UNLZ — [2026] [1C|2C] — [Apellido1, Apellido2]**
