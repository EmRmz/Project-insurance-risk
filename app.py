"""Grafica los resultados del programa en C. Uso: python app.py [EDAD] [CONDUCTORES]"""
import csv
import io
import os
import subprocess
import sys
from pathlib import Path

import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation


ROOT = Path(__file__).resolve().parent
DATA_FILE = ROOT / "data" / "raw" / "freMTPL2freq.arff"
C_PROGRAM = ROOT / ("age_risk.exe" if os.name == "nt" else "age_risk")
SEED = 42  # semilla fija: misma entrada -> misma simulación


def run_analysis(age, drivers):
    result = subprocess.run(
        [str(C_PROGRAM), "--data", str(DATA_FILE), "--age", str(age),
         "--drivers", str(drivers), "--seed", str(SEED)],
        capture_output=True, text=True,
    )
    if result.returncode != 0:
        sys.exit(f"El programa en C falló: {result.stderr.strip()}")
    return list(csv.DictReader(io.StringIO(result.stdout)))


def main():
    age = int(sys.argv[1]) if len(sys.argv) > 1 else 30
    drivers = int(sys.argv[2]) if len(sys.argv) > 2 else 10000

    if not DATA_FILE.exists():
        sys.exit(f"No se encontró el dataset: {DATA_FILE}")
    if not C_PROGRAM.exists():
        sys.exit("No se encontró el programa en C. Compílalo con: make")

    rows = run_analysis(age, drivers)
    ages = [int(r["age"]) for r in rows]
    exact = [float(r["exact_claims"]) for r in rows]      # E[X(t)]
    simulated = [float(r["mc_claims"]) for r in rows]     # Monte Carlo
    selected = next(i for i, r in enumerate(rows) if r["selected"] == "1")

    # Tabla en la terminal cada 5 años.
    print(f"{'Edad':>5} {'Tasa':>8} {'Exacto':>8} {'Monte Carlo':>12}")
    for r in rows:
        if int(r["age"]) % 5 == 0 or r["selected"] == "1":
            print(f"{r['age']:>5} {float(r['rate']):8.4f} "
                  f"{float(r['exact_claims']):8.3f} {float(r['mc_claims']):12.3f}")

    # picker=4: permite hacer clic en los puntos.
    fig, ax = plt.subplots(figsize=(10, 5.5))
    ax.plot(ages, exact, color="#257de0", linewidth=2,
            label="Exacto: λ(18) + λ(19) + … + λ(t)", picker=4)
    # La serie simulada empieza vacía: la animación la va llenando año por año.
    sim_line, = ax.plot([], [], "o", color="#f47230", markersize=5,
                        label=f"Monte Carlo con Knuth ({drivers:,} conductores)", picker=4)

    # Círculo y cuadro de texto del punto seleccionado.
    ring, = ax.plot([], [], "o", markersize=14, markerfacecolor="none", markeredgecolor="#333333")
    box = ax.annotate("", (0, 0), xytext=(30, -70), textcoords="offset points",
                      fontfamily="monospace",
                      bbox={"boxstyle": "round", "facecolor": "white", "edgecolor": "#999999"},
                      arrowprops={"arrowstyle": "-", "color": "#333333"})
    box.set_visible(False)

    def show_point(i):
        r = rows[i]
        box.xy = (ages[i], simulated[i])
        box.set_text(
            f"Edad {ages[i]} años (grupo {r['age_group']})\n"
            f"Tasa λ este año = {float(r['rate']):.4f}\n"
            f"Acumulado exacto:      {exact[i]:.4f}\n"
            f"Acumulado Monte Carlo: {simulated[i]:.4f}\n"
            f"Diferencia:            {simulated[i] - exact[i]:+.4f}"
        )
        # Puntos a la derecha: el cuadro va a la izquierda para no salirse.
        box.set_position((-280, -70) if ages[i] > 60 else (30, -70))
        ring.set_data([ages[i]], [simulated[i]])
        box.set_visible(True)
        fig.canvas.draw_idle()

    def on_pick(event):
        show_point(event.ind[0])

    fig.canvas.mpl_connect("pick_event", on_pick)

    def animate(frame):
        sim_line.set_data(ages[:frame + 1], simulated[:frame + 1])
        if frame == len(ages) - 1:
            show_point(selected)
        return sim_line,

    # Animación: un año cada 30 ms.
    animation = FuncAnimation(fig, animate, frames=len(ages), interval=30, repeat=False)

    ax.set_title("Siniestros acumulados promedio de un conductor desde los 18 años\n"
                 "(haz clic en un punto para comparar el valor exacto con el simulado)",
                 fontsize=11)
    ax.set_xlabel("Edad del conductor (años)")
    ax.set_ylabel("Siniestros acumulados X(t)")
    ax.set_xlim(15, 102)
    # Límite fijo porque al inicio la serie simulada está vacía.
    ax.set_ylim(0, max(exact + simulated) * 1.05)
    ax.grid(color="#e9edf2")
    ax.spines[["top", "right"]].set_visible(False)
    ax.legend(frameon=False, loc="upper left")
    fig.tight_layout()

    plt.show()
    return animation  # sin esta referencia, la animación se borra


if __name__ == "__main__":
    main()
