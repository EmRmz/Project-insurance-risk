# Riesgo de siniestro por edad: un sistema dinámico simulado con Monte Carlo

## Autor

Emiliano Ramirez Chavez

## Información de contacto

Repositorio: https://github.com/EmRmz/Project-insurance-risk

## Licencia

GNU General Public License v3.0. Ver [LICENSE](LICENSE).

---

## Instalación y ejecución

Requisitos: `gcc`, `make` y Python 3 (en Windows, usar WSL). El dataset viene incluido en `data/raw/`.

```bash
sudo apt install build-essential python3-venv python3-tk
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt

make        # compila
make test   # corre las pruebas
make run    # abre la gráfica (10 000 conductores)
make run DRIVERS=50000
```

---

## Introducción

El riesgo de tener un accidente cambia con la edad. Este proyecto modela la vida de un conductor como un **sistema dinámico**: su estado es el número de siniestros acumulados, que crece cada año según su edad. Las tasas se obtienen de 678 013 pólizas reales de seguros de auto de Francia (*freMTPL2freq*) y el sistema se resuelve con **Poisson**, el **método de Knuth** y **Monte Carlo**.

**Objetivo:** estimar cuántos siniestros acumula en promedio un conductor de los 18 a los 100 años y validar la simulación con el valor exacto.

---

## Metodología

1. **Tasa por edad.** En cada uno de los 16 grupos de edad (18-19, 20-24, …, 90+), los siniestros por año siguen una Poisson de tasa $\lambda = S/E$, donde $S$ son los siniestros y $E$ los años asegurados del grupo.

2. **Sistema dinámico.** $X(t)$ son los siniestros acumulados a la edad $t$:

```math
X(17) = 0, \qquad X(t) = X(t-1) + K(t), \qquad K(t) \sim \text{Poisson}(\lambda_t)
```

3. **Método de Knuth.** $K(t)$ se genera multiplicando números aleatorios uniformes hasta que el producto baja de $e^{-\lambda}$; el número de multiplicaciones es el valor Poisson.

4. **Monte Carlo y validación.** Se simulan $N$ conductores y se compara su promedio con el valor exacto:

```math
\hat{X}(t) = \frac{1}{N}\sum_{i=1}^{N} X_i(t) \qquad E[X(t)] = \lambda_{18} + \lambda_{19} + \dots + \lambda_t
```

---

## Implementación

- [src/age_risk.c](src/age_risk.c) (C): lee el dataset, calcula λ, simula los $N$ conductores con Knuth (semilla 42) y escribe una tabla CSV por edad.
- [app.py](app.py) (Python + matplotlib): ejecuta el programa en C y grafica la línea exacta y los puntos de Monte Carlo con una animación. Al hacer clic en un punto muestra ambos valores y su diferencia.

---

## Pruebas

[tests/test_age_risk.c](tests/test_age_risk.c), con `make test`, comprueba:

- que cada edad cae en su grupo correcto;
- que Knuth genera una Poisson correcta (media ≈ λ);
- que Monte Carlo converge al valor exacto al aumentar las muestras;
- que la simulación dinámica da el resultado esperado con un dataset pequeño;
- que el programa marca error si falta un grupo de edad.

Resultado: `Todas las pruebas pasaron (0 fallas)`.

---

## Resultados

**Tasa de siniestros por grupo de edad:**

| Grupo | λ | Grupo | λ |
| --- | --- | --- | --- |
| 18-19 | 0.274 | 55-59 | 0.090 |
| 20-24 | 0.181 | 60-64 | 0.093 |
| 25-29 | 0.112 | 65-69 | 0.093 |
| 30-34 | 0.090 | 70-74 | 0.093 |
| 35-39 | 0.088 | 75-79 | 0.102 |
| 40-44 | 0.098 | 80-84 | 0.089 |
| 45-49 | 0.108 | 85-89 | 0.127 |
| 50-54 | 0.104 | 90+ | 0.086 |

**Siniestros acumulados** ($N$ = 10 000):

| Edad | Exacto | Monte Carlo |
| --- | --- | --- |
| 25 | 1.565 | 1.586 |
| 40 | 3.006 | 3.051 |
| 60 | 5.000 | 5.059 |
| 80 | 6.899 | 6.961 |
| 100 | 8.834 | 8.899 |

Con $N$ = 10 000 el error máximo es 1.7 %; con $N$ = 100 000 baja a 0.6 %.

**Gráfica de `app.py`** (`make run`, edad 30, $N$ = 10 000):

![Siniestros acumulados: valor exacto contra Monte Carlo](docs/grafica.png)

La línea azul es el valor exacto y los puntos naranjas son Monte Carlo. Al hacer clic en un punto se muestran ambos valores y su diferencia.

---

## Conclusiones

- Los conductores de 18-19 años tienen la tasa más alta (0.274), unas tres veces la de un adulto (≈ 0.09); por eso los siniestros se acumulan más rápido en los primeros años.
- En promedio, un conductor acumula 1.6 siniestros a los 25 años y 8.8 a los 100.
- Monte Carlo con Knuth reproduce el valor exacto y el error baja al aumentar $N$, lo que valida la simulación.

---

## Bibliografía

1. Knuth, D. E. (1997). *The Art of Computer Programming, Vol. 2: Seminumerical Algorithms* (3.ª ed.). Addison-Wesley.
2. Ross, S. M. (2013). *Simulation* (5.ª ed.). Academic Press.
3. Metropolis, N., & Ulam, S. (1949). The Monte Carlo Method. *Journal of the American Statistical Association*, 44(247), 335-341.
4. Dutang, C., & Charpentier, A. *CASdatasets* (paquete de R). Dataset *freMTPL2freq*.

Se utilizo Claude opus 5.5
