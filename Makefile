# Compilador y opciones (C11, optimizado y con todas las advertencias).
CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -pedantic
LDLIBS = -lm  # librería matemática, necesaria para exp()

# make        -> compila el programa principal
age_risk: src/age_risk.c src/age_risk.h
	$(CC) $(CFLAGS) -o $@ src/age_risk.c $(LDLIBS)

# Compila el programa de pruebas
test_age_risk: tests/test_age_risk.c src/age_risk.c src/age_risk.h
	$(CC) $(CFLAGS) -o $@ tests/test_age_risk.c $(LDLIBS)

# make test   -> compila y corre las pruebas
test: test_age_risk
	./test_age_risk

# make run    -> compila y abre la gráfica
run: age_risk
	python app.py

# make clean  -> borra los ejecutables
clean:
	rm -f age_risk age_risk.exe test_age_risk test_age_risk.exe

.PHONY: test run clean
