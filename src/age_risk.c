/*
 * Riesgo de siniestro por edad: sistema dinámico simulado con Monte Carlo.
 *
 * Estado de cada conductor: X(t) = siniestros acumulados a la edad t.
 *     X(t) = X(t-1) + K(t),   K(t) ~ Poisson(λ de su edad), generado con Knuth.
 * Monte Carlo: promedio de X(t) en N conductores.
 * Valor exacto: E[X(t)] = λ(18) + λ(19) + ... + λ(t).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "age_risk.h"

#define AGE_GROUPS 16
#define MIN_AGE 18
#define MAX_AGE 100
#define MAX_DRIVERS 100000

typedef struct {
    long policies;
    double claims;   /* S: suma de siniestros */
    double exposure; /* E: suma de años asegurados */
} AgeStats;

static const char *const GROUP_NAMES[AGE_GROUPS] = {
    "18-19", "20-24", "25-29", "30-34", "35-39", "40-44", "45-49", "50-54",
    "55-59", "60-64", "65-69", "70-74", "75-79", "80-84", "85-89", "90+"
};

/* Grupo de edad (0 a 15), o -1 si la edad está fuera de rango. */
int age_group_index(int age)
{
    if (age < MIN_AGE || age > MAX_AGE)
        return -1;
    if (age < 20)
        return 0;
    if (age >= 90)
        return AGE_GROUPS - 1;
    return 1 + (age - 20) / 5;
}

/* Uniforme en [0, 1). Usa dos rand() porque en Windows RAND_MAX es solo 32767. */
static double random_uniform(void)
{
    const double base = (double)RAND_MAX + 1.0;
    return (rand() * base + rand()) / (base * base);
}

/*
 * Método de Knuth: multiplica números aleatorios hasta que el producto baja
 * de e^(-λ). El número de multiplicaciones antes de bajar sigue una Poisson(λ).
 */
static int poisson_sample(double rate)
{
    double limit = exp(-rate);
    double product = random_uniform();
    int claims = 0;
    while (product > limit) {
        claims++;
        product *= random_uniform();
    }
    return claims;
}

/*
 * Suma siniestros y exposición por grupo de edad.
 * Columnas del .arff: 1 = ClaimNb (siniestros), 2 = Exposure, 6 = DrivAge (edad).
 */
static int read_data(const char *path, AgeStats *stats, FILE *errors)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        fprintf(errors, "No se pudo abrir el dataset: %s\n", path);
        return 0;
    }

    char line[1024];
    while (fgets(line, sizeof line, file) != NULL) {
        /* Saltar encabezados (@), comentarios (%) y líneas vacías. */
        if (line[0] == '@' || line[0] == '%' || line[0] == '\n' || line[0] == '\r')
            continue;

        double claims = -1, exposure = 0;
        int age = 0;
        char *field = strtok(line, ",");
        for (int column = 0; field != NULL && column <= 6; column++) {
            if (column == 1)
                claims = atof(field);
            else if (column == 2)
                exposure = atof(field);
            else if (column == 6)
                age = atoi(field);
            field = strtok(NULL, ",");
        }

        int group = age_group_index(age);
        if (group < 0 || claims < 0 || exposure <= 0)
            continue;

        stats[group].policies++;
        stats[group].claims += claims;
        stats[group].exposure += exposure;
    }
    fclose(file);
    return 1;
}

int run_analysis(const char *path, int selected_age, int drivers, unsigned int seed,
                 FILE *output, FILE *errors)
{
    if (age_group_index(selected_age) < 0 || drivers < 1 || drivers > MAX_DRIVERS) {
        fprintf(errors, "Edad o cantidad de conductores fuera de rango.\n");
        return 0;
    }

    AgeStats stats[AGE_GROUPS] = {{0}};
    if (!read_data(path, stats, errors))
        return 0;

    /* Tasa de Poisson de cada grupo: λ = S / E. */
    double rates[AGE_GROUPS];
    for (int g = 0; g < AGE_GROUPS; g++) {
        if (stats[g].policies == 0) {
            fprintf(errors, "No hay pólizas válidas para el grupo de edad %s.\n",
                    GROUP_NAMES[g]);
            return 0;
        }
        rates[g] = stats[g].claims / stats[g].exposure;
    }

    /* Simulación dinámica: cada conductor vive de los 18 a los 100 años. */
    srand(seed);
    double total[MAX_AGE + 1] = {0}; /* suma de X(t) de todos los conductores */
    for (int d = 0; d < drivers; d++) {
        int accumulated = 0;
        for (int age = MIN_AGE; age <= MAX_AGE; age++) {
            accumulated += poisson_sample(rates[age_group_index(age)]); /* X(t) = X(t-1) + K(t) */
            total[age] += accumulated;
        }
    }

    fprintf(output, "age,age_group,rate,exact_claims,mc_claims,selected\n");
    double exact = 0;
    for (int age = MIN_AGE; age <= MAX_AGE; age++) {
        int g = age_group_index(age);
        exact += rates[g];
        double mc = total[age] / drivers;
        fprintf(output, "%d,%s,%.6f,%.6f,%.6f,%d\n",
                age, GROUP_NAMES[g], rates[g], exact, mc, age == selected_age);
    }
    return 1;
}

/* Las pruebas definen AGE_RISK_NO_MAIN para usar este archivo sin su main(). */
#ifndef AGE_RISK_NO_MAIN
static void usage(const char *program)
{
    fprintf(stderr,
            "Uso: %s --data ARCHIVO --age EDAD [--drivers N] [--seed SEMILLA]\n"
            "  EDAD: %d-%d; N: 1-%d (por defecto 10000)\n",
            program, MIN_AGE, MAX_AGE, MAX_DRIVERS);
}

int main(int argc, char **argv)
{
    const char *path = NULL;
    int age = -1;
    int drivers = 10000;
    unsigned int seed = (unsigned int)time(NULL);

    for (int i = 1; i + 1 < argc; i += 2) {
        if (strcmp(argv[i], "--data") == 0)
            path = argv[i + 1];
        else if (strcmp(argv[i], "--age") == 0)
            age = atoi(argv[i + 1]);
        else if (strcmp(argv[i], "--drivers") == 0)
            drivers = atoi(argv[i + 1]);
        else if (strcmp(argv[i], "--seed") == 0)
            seed = (unsigned int)atoi(argv[i + 1]);
        else {
            usage(argv[0]);
            return 2;
        }
    }
    if (path == NULL || argc % 2 == 0) {
        usage(argv[0]);
        return 2;
    }
    return run_analysis(path, age, drivers, seed, stdout, stderr) ? 0 : 1;
}
#endif
