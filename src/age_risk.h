#ifndef AGE_RISK_H
#define AGE_RISK_H

#include <stdio.h>

int age_group_index(int age);

/* Escribe en `output` la tabla CSV por edad. Devuelve 1 si todo salió bien, 0 si hubo error. */
int run_analysis(const char *path, int selected_age, int drivers, unsigned int seed,
                 FILE *output, FILE *errors);

#endif
