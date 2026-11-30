"""Grafica los resultados del programa en C con matplotlib.

Uso: python app.py [EDAD] [ANIOS]
Ejemplo: python app.py 30 10000
"""
import csv
import io
import os
import subprocess
import sys
from pathlib import Path

import matplotlib.pyplot as plt


ROOT = Path(__file__).resolve().parent
DATA_FILE = ROOT / "data" / "raw" / "freMTPL2freq.arff"
C_PROGRAM = ROOT / ("age_risk.exe" if os.name == "nt" else "age_risk")
SEED = 42  # semilla fija: misma entrada -> misma simulación


def run_analysis(age, years):
    """Ejecuta el programa en C y devuelve sus filas CSV como diccionarios."""
    result = subprocess.run(
        [str(C_PROGRAM), "--data", str(DATA_FILE), "--age", str(age),
         "--years", str(years), "--seed", str(SEED)],
        capture_output=True, text=True,
    )
    if result.returncode != 0:
        sys.exit(f"El programa en C falló: {result.stderr.strip()}")
    return list(csv.DictReader(io.StringIO(result.stdout)))


def main():
    # Leer edad y años a simular de la línea de comandos (o usar 30 y 10 000).
    age = int(sys.argv[1]) if len(sys.argv) > 1 else 30
    years = int(sys.argv[2]) if len(sys.argv) > 2 else 10000

    # Revisar que existan el dataset y el programa en C compilado.
    if not DATA_FILE.exists():
        sys.exit(f"No se encontró el dataset: {DATA_FILE}")
    if not C_PROGRAM.exists():
        sys.exit("No se encontró el programa en C. Compílalo con: make")

    # Todos los cálculos los hace el programa en C; aquí solo se leen sus resultados.
    rows = run_analysis(age, years)
    ages = [float(r["age_center"]) for r in rows]                 # eje x
    exact = [float(r["exact_probability"]) for r in rows]         # P = 1 - e^(-λ)
    simulated = [float(r["mc_probability"]) for r in rows]        # p̂ = A / N
    # Posición en la lista del grupo de la edad elegida.
    selected = rows.index(next(r for r in rows if r["selected"] == "1"))

    # Tabla en la terminal: lo mismo que la gráfica, en números.
    print(f"{'Edad':>6} {'Tasa':>8} {'Exacta':>8} {'Monte Carlo':>12}")
    for r in rows:
        print(f"{r['age_group']:>6} {float(r['rate']):8.4f} "
              f"{float(r['exact_probability']):8.2%} {float(r['mc_probability']):12.2%}")

    # Gráfica: línea azul = exacta, puntos naranjas = Monte Carlo.
    # picker=6 permite hacer clic en un punto (a 6 píxeles o menos).
    fig, ax = plt.subplots(figsize=(10, 5.5))
    ax.plot(ages, exact, "o-", color="#257de0", linewidth=2, markersize=5,
            label="Exacta: 1 − e^(−λ)", picker=6)
    ax.plot(ages, simulated, "o", color="#f47230", markersize=8,
            markeredgecolor="white", label=f"Monte Carlo con Knuth (N = {years:,})", picker=6)

    # Círculo y cuadro de texto que se mueven al punto que se seleccione.
    ring, = ax.plot([], [], "o", markersize=16, markerfacecolor="none", markeredgecolor="#333333")
    box = ax.annotate("", (0, 0), xytext=(30, 40), textcoords="offset points",
                      fontfamily="monospace",
                      bbox={"boxstyle": "round", "facecolor": "white", "edgecolor": "#999999"},
                      arrowprops={"arrowstyle": "-", "color": "#333333"})

    def show_point(i):
        """Muestra la probabilidad exacta y la simulada del grupo i."""
        r = rows[i]
        box.xy = (ages[i], simulated[i])
        box.set_text(
            f"Edad {r['age_group']} años\n"
            f"Tasa λ = {float(r['rate']):.4f}\n"
            f"Exacta:      {exact[i]:.4%}\n"
            f"Monte Carlo: {simulated[i]:.4%}\n"
            f"Diferencia:  {simulated[i] - exact[i]:+.4%}"
        )
        # Si el punto está a la derecha, el cuadro se dibuja a la izquierda.
        box.set_position((-200, 40) if ages[i] > 70 else (30, 40))
        ring.set_data([ages[i]], [simulated[i]])
        fig.canvas.draw_idle()

    def on_pick(event):
        """Se llama al hacer clic en un punto; event.ind dice cuál punto fue."""
        show_point(event.ind[0])

    fig.canvas.mpl_connect("pick_event", on_pick)  # conectar el clic con on_pick
    show_point(selected)  # empieza mostrando la edad elegida

    # Títulos, ejes en porcentaje y estilo limpio.
    ax.set_title("Probabilidad de al menos un siniestro en un año, por edad\n"
                 "(haz clic en un punto para comparar la exacta con la simulada)", fontsize=11)
    ax.set_xlabel("Edad del conductor (años)")
    ax.set_ylabel("Probabilidad")
    ax.yaxis.set_major_formatter(lambda v, _: f"{v:.0%}")
    ax.set_xlim(15, 100)
    ax.set_ylim(bottom=0)
    ax.grid(color="#e9edf2")
    ax.spines[["top", "right"]].set_visible(False)
    ax.legend(frameon=False)
    fig.tight_layout()

    plt.show()  # abre la ventana interactiva (no se guarda ninguna imagen)


if __name__ == "__main__":
    main()
