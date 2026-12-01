# Riesgo de siniestro por edad: un sistema dinámico simulado con Monte Carlo

## Autor

- Emiliano Ramirez Chavez

## Información de contacto

- Repositorio: https://github.com/EmRmz/Project-insurance-risk

## Licencia

Este proyecto se distribuye bajo la licencia **GNU General Public License v3.0**. El texto completo está en el archivo [LICENSE](LICENSE).

---

## Instalación y ejecución

**Requisitos:** compilador de C (`gcc`), `make` y Python 3. En Windows se recomienda usar WSL (Ubuntu).

El dataset ya viene incluido en `data/raw/freMTPL2freq.arff`.

```bash
# 1. Instalar gcc, make y Python (Ubuntu / WSL)
sudo apt install build-essential python3-venv python3-tk

# 2. Crear el entorno de Python e instalar matplotlib
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt

# 3. Compilar, probar y ejecutar
make        # compila el programa en C
make test   # corre las pruebas
make run    # abre la gráfica
```

Para elegir la edad a mostrar y el número de conductores simulados:

```bash
python app.py 30 10000
```

Uso directo del programa en C (imprime una tabla CSV):

```bash
./age_risk --data data/raw/freMTPL2freq.arff --age 30 --drivers 10000 --seed 42
```

---

## Introducción

Las aseguradoras de autos necesitan saber cuántos siniestros puede tener un conductor a lo largo del tiempo. Ese riesgo no es igual a todas las edades: los conductores jóvenes suelen tener más accidentes que los adultos.

En este proyecto se modela la vida de un conductor como un **sistema dinámico**. Su estado es el número de siniestros que lleva acumulados, y ese estado cambia cada año según su edad. Las tasas de siniestros se obtienen de 678 013 pólizas reales de seguros de auto de Francia (dataset *freMTPL2freq*). El sistema se resuelve por **simulación Monte Carlo**, usando la **distribución de Poisson** y el **método de Knuth**.

**Objetivo:** estimar, por simulación, cuántos siniestros acumula en promedio un conductor desde los 18 hasta los 100 años, y validar la simulación comparándola con el valor exacto.

---

## Metodología

**1. Tasa de siniestros por edad.** Los conductores se dividen en 16 grupos de edad (18-19, 20-24, …, 85-89, 90+). En cada grupo, el número de siniestros en un año se modela con una **distribución de Poisson** de tasa λ:

```math
\lambda = \frac{S}{E}
```

donde $S$ es la suma de siniestros del grupo y $E$ la suma de años asegurados (exposición). Se descartan las pólizas con edad fuera de 18-100 o con exposición 0.

**2. Sistema dinámico.** El estado de un conductor es $X(t)$, los siniestros acumulados hasta la edad $t$. Empieza en 0 y cada año se suman los siniestros de ese año:

```math
X(17) = 0 \qquad X(t) = X(t-1) + K(t), \qquad K(t) \sim \text{Poisson}(\lambda_t), \qquad t = 18, \dots, 100
```

**3. Método de Knuth.** Para generar $K(t)$ se multiplican números aleatorios uniformes $U_1 U_2 \cdots$ hasta que el producto baja de $e^{-\lambda}$. El número de multiplicaciones antes de bajar sigue una distribución de Poisson de tasa λ.

**4. Monte Carlo.** Se simula la vida completa de $N$ conductores y se promedia su estado en cada edad:

```math
\hat{X}(t) = \frac{1}{N}\sum_{i=1}^{N} X_i(t)
```

**5. Validación.** Como la media de una Poisson es λ, el valor exacto es la suma de las tasas:

```math
E[X(t)] = \lambda_{18} + \lambda_{19} + \dots + \lambda_t
```

Si $\hat{X}(t)$ se acerca a $E[X(t)]$, la simulación es correcta.

| Símbolo | Significado |
| --- | --- |
| $S$ | Siniestros del grupo de edad |
| $E$ | Años asegurados del grupo de edad |
| $\lambda_t$ | Tasa de siniestros a la edad $t$ |
| $X(t)$ | Siniestros acumulados a la edad $t$ (estado del sistema) |
| $K(t)$ | Siniestros en el año de edad $t$ |
| $\hat{X}(t)$ | Estimación por Monte Carlo |
| $N$ | Conductores simulados |

---

## Implementación

El cálculo se hace en **C** y la gráfica en **Python**:

```
├── src/age_risk.c        # lectura de datos, tasas, Knuth y Monte Carlo
├── src/age_risk.h
├── tests/test_age_risk.c # pruebas en C
├── data/raw/             # dataset freMTPL2freq.arff
├── app.py                # gráfica con matplotlib
├── Makefile
└── requirements.txt
```

**Programa en C** ([src/age_risk.c](src/age_risk.c)):

| Función | Qué hace |
| --- | --- |
| `read_data` | Lee el `.arff` y suma siniestros y exposición por grupo de edad |
| `age_group_index` | Devuelve el grupo de una edad |
| `random_uniform` | Número aleatorio en [0, 1) (combina dos llamadas a `rand()`) |
| `poisson_sample` | Genera un valor Poisson con el método de Knuth |
| `run_analysis` | Calcula λ, simula los $N$ conductores y escribe la tabla CSV |

La salida es una tabla CSV con una fila por edad: `age, age_group, rate, exact_claims, mc_claims, selected`.

**Gráfica** ([app.py](app.py)): ejecuta el programa en C, lee la tabla y dibuja con matplotlib la línea exacta y los puntos de Monte Carlo. Los puntos aparecen con una animación, año por año. Al hacer clic en un punto se muestran los valores exactos, los simulados y su diferencia.

**Parámetros:**

| Parámetro | Valor |
| --- | --- |
| Edades simuladas | 18 a 100 años (un paso = un año) |
| Grupos de edad | 16 (18-19, 20-24, …, 85-89, 90+) |
| Conductores simulados $N$ | 10 000 (por defecto, máximo 100 000) |
| Semilla | 42 (fija, para que los resultados se puedan repetir) |

---

## Pruebas

Las pruebas están en [tests/test_age_risk.c](tests/test_age_risk.c) y se ejecutan con `make test`:

| Prueba | Qué comprueba |
| --- | --- |
| `test_age_groups` | Cada edad cae en el grupo correcto, incluyendo los bordes (17, 18, 100, 101) |
| `test_poisson_simulation` | Knuth genera una Poisson correcta: con λ = 0.1, la media simulada es ≈ λ y la proporción de años con siniestro es ≈ $1 - e^{-\lambda}$ |
| `test_convergence_with_more_samples` | Monte Carlo converge al valor exacto con 1 000, 10 000, 100 000 y 1 000 000 de muestras |
| `test_dynamic_simulation` | Con un dataset pequeño de resultado conocido, el acumulado exacto es correcto (0.5, 1.0, …, 1.5) y el simulado se acerca a 1.5 |
| `test_missing_group` | Si un grupo de edad no tiene pólizas, el programa marca error |

Resultado: `Todas las pruebas pasaron (0 fallas)`.

---

## Resultados

**Tasa de siniestros por grupo de edad** (obtenida de los datos):

| Grupo | λ (siniestros/año) | Grupo | λ (siniestros/año) |
| --- | --- | --- | --- |
| 18-19 | 0.2741 | 55-59 | 0.0900 |
| 20-24 | 0.1809 | 60-64 | 0.0930 |
| 25-29 | 0.1124 | 65-69 | 0.0926 |
| 30-34 | 0.0901 | 70-74 | 0.0928 |
| 35-39 | 0.0885 | 75-79 | 0.1023 |
| 40-44 | 0.0979 | 80-84 | 0.0892 |
| 45-49 | 0.1083 | 85-89 | 0.1266 |
| 50-54 | 0.1035 | 90+ | 0.0859 |

**Siniestros acumulados** ($N$ = 10 000 conductores, semilla 42):

| Edad | Exacto $E[X(t)]$ | Monte Carlo $\hat{X}(t)$ | Diferencia |
| --- | --- | --- | --- |
| 18 | 0.274 | 0.276 | +0.002 |
| 25 | 1.565 | 1.586 | +0.021 |
| 30 | 2.105 | 2.133 | +0.028 |
| 40 | 3.006 | 3.051 | +0.045 |
| 50 | 4.042 | 4.089 | +0.046 |
| 60 | 5.000 | 5.059 | +0.059 |
| 70 | 5.928 | 5.989 | +0.061 |
| 80 | 6.899 | 6.961 | +0.062 |
| 90 | 7.975 | 8.040 | +0.065 |
| 100 | 8.834 | 8.899 | +0.065 |

La diferencia más grande es de 1.7 %.

**Más conductores, menos error** (edad 100, $N$ = 100 000, valor exacto 8.834):

| Semilla | Monte Carlo | Diferencia |
| --- | --- | --- |
| 1 | 8.834 | +0.000 |
| 2 | 8.843 | +0.009 |
| 3 | 8.849 | +0.016 |
| 42 | 8.830 | −0.004 |

---

## Conclusiones

- Los conductores de **18-19 años** tienen la tasa más alta (0.274 siniestros por año), unas tres veces la de un adulto de 30 a 70 años (≈ 0.09). El riesgo baja rápido hasta los 30 años y después se mantiene casi constante.
- Por eso el sistema dinámico crece **más rápido en los primeros años**: a los 25 años un conductor ya acumula en promedio 1.6 siniestros, y a los 100 años, 8.8.
- La simulación Monte Carlo con el método de Knuth reproduce el valor exacto con un error menor a 2 % con 10 000 conductores; con 100 000 conductores, el error a los 100 años baja a menos de 0.2 %. Esto **valida la simulación**.
- El modelo es sencillo a propósito: supone que todos los conductores de un mismo grupo de edad tienen la misma tasa y que los siniestros de cada año son independientes. No toma en cuenta otras variables del dataset, como la región o el tipo de vehículo.

---

## Bibliografía

1. Knuth, D. E. (1997). *The Art of Computer Programming, Vol. 2: Seminumerical Algorithms* (3.ª ed.). Addison-Wesley.
2. Ross, S. M. (2013). *Simulation* (5.ª ed.). Academic Press.
3. Metropolis, N., & Ulam, S. (1949). The Monte Carlo Method. *Journal of the American Statistical Association*, 44(247), 335-341.
4. Dutang, C., & Charpentier, A. *CASdatasets: Insurance datasets* (paquete de R). Dataset *freMTPL2freq*.
5. OpenML. *freMTPL2freq* (dataset 41214). https://www.openml.org/d/41214
6. Hunter, J. D. (2007). Matplotlib: A 2D Graphics Environment. *Computing in Science & Engineering*, 9(3), 90-95.
