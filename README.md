# Riesgo de siniestro por edad

Proyecto final de **Modelado y Simulación**. Estima, por grupo de edad, la probabilidad de que un conductor tenga **al menos un siniestro en un año**, usando pólizas reales de seguros de auto de Francia (dataset *freMTPL2freq*).

- **C**: lee los datos, calcula las tasas y ejecuta la simulación Monte Carlo.
- **Python (matplotlib)**: grafica los resultados.

---

## Modelo

El número de siniestros por año sigue una **distribución de Poisson** con tasa λ, estimada a partir de los datos:

```math
\lambda = \frac{S}{E} \qquad P = 1 - e^{-\lambda} \qquad \hat{p} = \frac{A}{N}
```

| Símbolo | Significado |
| --- | --- |
| $S$ | Siniestros del grupo |
| $E$ | Años asegurados del grupo |
| $P$ | Probabilidad exacta de al menos un siniestro |
| $\hat{p}$ | Estimación por Monte Carlo |
| $A$ | Años simulados con al menos un siniestro |
| $N$ | Años simulados en total |

La probabilidad se estima con el **método de Monte Carlo**: se simulan $N$ años (cada uno con el **método de Knuth**) y se compara $\hat{p}$ con $P$ para validar la simulación.

### Parámetros

| Parámetro | Valor |
| --- | --- |
| Edades válidas | 18 a 100 años |
| Grupos de edad | 18-19, 20-24, …, 85-89, 90+ |
| Años simulados | 10 000 (por defecto) |
| Semilla | 42 |

---

## Uso

**Requisitos:** compilador de C, `make` y Python 3.

El dataset ya viene incluido en `data/raw/freMTPL2freq.arff`.

```bash
pip install -r requirements.txt
make        # compila
make test   # corre las pruebas
make run    # abre la gráfica
```

Para elegir edad y años simulados: `python app.py 30 10000`. Haz clic en un punto de la gráfica para ver la probabilidad exacta, la simulada y su diferencia.

Uso directo del programa en C:

```bash
./age_risk --data data/raw/freMTPL2freq.arff --age 30 --years 10000 --seed 42
```

> En WSL, instala `python3-tk` para que se abra la ventana de la gráfica.

---

## Estructura

```
├── src/          # age_risk.c, age_risk.h
├── tests/        # pruebas en C
├── data/raw/     # dataset
├── app.py        # gráfica
└── Makefile
```
