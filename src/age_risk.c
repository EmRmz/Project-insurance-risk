/*
 * Riesgo de siniestro por edad.
 *
 * Qué hace este programa:
 *   1. Lee el dataset de pólizas (freMTPL2freq.arff).
 *   2. Agrupa las pólizas por edad y suma siniestros (S) y años asegurados (E).
 *   3. Calcula la tasa de Poisson de cada grupo: λ = S / E.
 *   4. Calcula la probabilidad exacta de al menos un siniestro: P = 1 - e^(-λ).
 *   5. Estima esa misma probabilidad con Monte Carlo, simulando N años con el
 *      método de Knuth: p̂ = A / N (A = años simulados con al menos un siniestro).
 *   6. Imprime una tabla CSV que luego grafica app.py.
 */
#include <math.h>   /* exp() */
#include <stdio.h>  /* archivos e impresión */
#include <stdlib.h> /* rand(), srand(), atof(), atoi() */
#include <string.h> /* strtok(), strcmp() */
#include <time.h>   /* time() para la semilla por defecto */

#include "age_risk.h"

#define AGE_GROUPS 16     /* cantidad de grupos de edad */
#define MAX_AGE 100       /* edad máxima aceptada */
#define MAX_YEARS 1000000 /* máximo de años que se pueden simular */

/* Totales de un grupo de edad, acumulados al leer el dataset. */
typedef struct {
    long policies;   /* número de pólizas del grupo */
    double claims;   /* suma de siniestros */
    double exposure; /* suma de años asegurados */
} AgeStats;

/* Nombre de cada grupo de edad (el primero es de 2 años, el último abierto). */
static const char *const GROUP_NAMES[AGE_GROUPS] = {
    "18-19", "20-24", "25-29", "30-34", "35-39", "40-44", "45-49", "50-54",
    "55-59", "60-64", "65-69", "70-74", "75-79", "80-84", "85-89", "90+"
};

/* Edad que representa a cada grupo en el eje x de la gráfica. */
static const double GROUP_CENTERS[AGE_GROUPS] = {
    18.5, 22, 27, 32, 37, 42, 47, 52, 57, 62, 67, 72, 77, 82, 87, 95
};

/* Devuelve el número de grupo (0 a 15) de una edad, o -1 si está fuera de rango. */
int age_group_index(int age)
{
    if (age < 18 || age > MAX_AGE)
        return -1;                /* fuera de rango: no se usa */
    if (age < 20)
        return 0;                 /* 18-19 */
    if (age >= 90)
        return AGE_GROUPS - 1;    /* 90+ */
    return 1 + (age - 20) / 5;    /* grupos de 5 años: 20-24 -> 1, 25-29 -> 2, ... */
}

/*
 * Número pseudoaleatorio uniforme en [0, 1).
 * Se combinan dos llamadas a rand() porque en Windows RAND_MAX es solo 32767.
 */
static double random_uniform(void)
{
    const double base = (double)RAND_MAX + 1.0;
    /* El primer rand() da la parte "gruesa" y el segundo afina los decimales. */
    return (rand() * base + rand()) / (base * base);
}

/*
 * Simula cuántos siniestros tiene un conductor en un año (Poisson de tasa λ).
 * Método de Knuth: se multiplican números aleatorios hasta que el producto
 * baja de e^(-λ). El número de multiplicaciones antes de bajar es el resultado.
 */
static int poisson_sample(double rate)
{
    double limit = exp(-rate);         /* e^(-λ): probabilidad de 0 siniestros */
    double product = random_uniform(); /* primer número aleatorio U1 */
    int claims = 0;
    while (product > limit) {          /* mientras U1·U2·...·Uk > e^(-λ) */
        claims++;                      /* cuenta un siniestro más */
        product *= random_uniform();   /* multiplica por otro número aleatorio */
    }
    return claims;                     /* número de siniestros simulados en el año */
}

/*
 * Lee el archivo .arff y suma pólizas, siniestros y exposición por grupo de edad.
 * Columnas que se usan: 1 = ClaimNb (siniestros), 2 = Exposure, 6 = DrivAge (edad).
 */
static int read_data(const char *path, AgeStats *stats, FILE *errors)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        fprintf(errors, "No se pudo abrir el dataset: %s\n", path);
        return 0;
    }

    char line[1024];          /* una línea del archivo = una póliza */
    long valid_policies = 0;  /* pólizas que sí se usaron */
    while (fgets(line, sizeof line, file) != NULL) {
        /* Saltar encabezados (@...), comentarios (%...) y líneas vacías. */
        if (line[0] == '@' || line[0] == '%' || line[0] == '\n' || line[0] == '\r')
            continue;

        /* Separar la línea por comas y quedarse solo con las columnas 1, 2 y 6. */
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
            continue; /* registro incompleto o fuera de rango */

        /* Sumar la póliza a los totales de su grupo de edad. */
        stats[group].policies++;
        stats[group].claims += claims;
        stats[group].exposure += exposure;
        valid_policies++;
    }
    fclose(file);

    if (valid_policies == 0) {
        fprintf(errors, "El dataset no contiene pólizas adultas válidas.\n");
        return 0;
    }
    return 1;
}

/*
 * Calcula la tasa de cada grupo, ejecuta Monte Carlo y escribe una tabla CSV.
 * years = cuántos años se simulan por grupo (N de Monte Carlo).
 */
int run_analysis(const char *path, int selected_age, int years, unsigned int seed,
                 FILE *output, FILE *errors)
{
    /* 1. Validar la edad elegida y la cantidad de años a simular. */
    int selected_group = age_group_index(selected_age);
    if (selected_group < 0 || years < 1 || years > MAX_YEARS) {
        fprintf(errors, "Edad o cantidad de años simulados fuera de rango.\n");
        return 0;
    }

    /* 2. Leer el dataset y obtener S y E de cada grupo. */
    AgeStats stats[AGE_GROUPS] = {{0}};
    if (!read_data(path, stats, errors))
        return 0;

    if (stats[selected_group].policies == 0) {
        fprintf(errors, "No hay pólizas válidas para el grupo de edad %s.\n",
                GROUP_NAMES[selected_group]);
        return 0;
    }

    /* 3. Iniciar el generador aleatorio: misma semilla -> misma simulación. */
    srand(seed);

    /* 4. Encabezado de la tabla CSV que lee app.py. */
    fprintf(output, "age_group,age_center,policies,claims,exposure,rate,"
                    "exact_probability,mc_probability,selected\n");

    /* 5. Para cada grupo de edad: modelo exacto + simulación Monte Carlo. */
    for (int i = 0; i < AGE_GROUPS; i++) {
        if (stats[i].policies == 0)
            continue; /* grupo sin datos: se omite */

        /* Modelo: tasa = siniestros / exposición, probabilidad exacta = 1 - e^(-tasa). */
        double rate = stats[i].claims / stats[i].exposure;
        double exact_probability = 1 - exp(-rate);

        /* Monte Carlo: contar en cuántos años simulados hubo al menos un siniestro. */
        int years_with_claim = 0;
        for (int year = 0; year < years; year++) {
            if (poisson_sample(rate) > 0)
                years_with_claim++;
        }
        double mc_probability = (double)years_with_claim / years; /* p̂ = A / N */

        /* Una fila por grupo; la última columna vale 1 en el grupo de la edad elegida. */
        fprintf(output, "%s,%.1f,%ld,%.0f,%.6f,%.6f,%.6f,%.6f,%d\n",
                GROUP_NAMES[i], GROUP_CENTERS[i], stats[i].policies, stats[i].claims,
                stats[i].exposure, rate, exact_probability, mc_probability,
                i == selected_group);
    }
    return 1;
}

/* Las pruebas definen AGE_RISK_NO_MAIN para usar este archivo sin su main(). */
#ifndef AGE_RISK_NO_MAIN

/* Muestra cómo se usa el programa cuando los argumentos están mal. */
static void usage(const char *program)
{
    fprintf(stderr,
            "Uso: %s --data ARCHIVO --age EDAD [--years ANIOS] [--seed SEMILLA]\n"
            "  EDAD: 18-%d; ANIOS: 1-%d (por defecto 10000)\n",
            program, MAX_AGE, MAX_YEARS);
}

/* Ejemplo: ./age_risk --data data/raw/freMTPL2freq.arff --age 30 --years 10000 --seed 42 */
int main(int argc, char **argv)
{
    /* Valores por defecto si no se pasan en la línea de comandos. */
    const char *path = NULL;
    int age = -1;
    int years = 10000;
    unsigned int seed = (unsigned int)time(NULL); /* sin --seed, cada corrida cambia */

    /* Leer los argumentos en pares: --opcion valor */
    for (int i = 1; i + 1 < argc; i += 2) {
        if (strcmp(argv[i], "--data") == 0)
            path = argv[i + 1];
        else if (strcmp(argv[i], "--age") == 0)
            age = atoi(argv[i + 1]);
        else if (strcmp(argv[i], "--years") == 0)
            years = atoi(argv[i + 1]);
        else if (strcmp(argv[i], "--seed") == 0)
            seed = (unsigned int)atoi(argv[i + 1]);
        else {
            usage(argv[0]);
            return 2;
        }
    }
    /* Falta el archivo o sobra un argumento sin valor. */
    if (path == NULL || argc % 2 == 0) {
        usage(argv[0]);
        return 2;
    }
    /* Código de salida: 0 = todo bien, 1 = error en el análisis. */
    return run_analysis(path, age, years, seed, stdout, stderr) ? 0 : 1;
}
#endif
