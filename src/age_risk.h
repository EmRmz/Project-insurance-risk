#ifndef AGE_RISK_H
#define AGE_RISK_H

#include <stdio.h>

/* Devuelve el grupo de edad (0 = 18-19, ..., 15 = 90+) o -1 si la edad no es válida. */
int age_group_index(int age);

/*
 * Lee el dataset, calcula λ, la probabilidad exacta y la de Monte Carlo por grupo,
 * y escribe la tabla CSV en `output`. Devuelve 1 si todo salió bien y 0 si hubo error
 * (el mensaje de error se escribe en `errors`).
 */
int run_analysis(const char *path, int selected_age, int years, unsigned int seed,
                 FILE *output, FILE *errors);

#endif
