/*
 * Pruebas del programa age_risk.c. Se ejecutan con: make test
 *
 * Se incluye el .c directamente (sin su main) para poder probar también las
 * funciones internas, como poisson_sample().
 */
#define AGE_RISK_NO_MAIN
#include "../src/age_risk.c"

static int failures; /* cuántas comprobaciones fallaron */

/* Si la condición es falsa, muestra la línea que falló y cuenta la falla. */
#define CHECK(condition)                                                      \
    do {                                                                         \
        if (!(condition)) {                                                      \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition);        \
            failures++;                                                         \
        }                                                                        \
    } while (0)

/* Cada edad cae en el grupo correcto, incluyendo los bordes (17, 18, 100, 101). */
static void test_age_groups(void)
{
    CHECK(age_group_index(17) == -1);
    CHECK(age_group_index(18) == 0);
    CHECK(age_group_index(19) == 0);
    CHECK(age_group_index(20) == 1);
    CHECK(age_group_index(24) == 1);
    CHECK(age_group_index(25) == 2);
    CHECK(age_group_index(89) == 14);
    CHECK(age_group_index(90) == 15);
    CHECK(age_group_index(100) == 15);
    CHECK(age_group_index(101) == -1);
}

/*
 * Knuth genera una Poisson correcta: con λ = 0.1 y muchos años simulados,
 * el promedio de siniestros debe ser ≈ λ y la proporción de años con
 * siniestro debe ser ≈ 1 - e^(-λ).
 */
static void test_poisson_simulation(void)
{
    const int trials = 200000;
    const double rate = 0.1;
    srand(12345); /* semilla fija para que la prueba siempre dé lo mismo */
    int years_with_claim = 0;
    long total_claims = 0;
    for (int i = 0; i < trials; i++) {
        int claims = poisson_sample(rate);
        total_claims += claims;
        years_with_claim += claims > 0;
    }
    double observed = (double)years_with_claim / trials;
    CHECK(fabs((double)total_claims / trials - rate) < 0.004);  /* media ≈ λ */
    CHECK(fabs(observed - (1 - exp(-rate))) < 0.005);           /* p̂ ≈ 1 - e^(-λ) */
}

/*
 * Monte Carlo converge: al simular 1 000, 10 000, 100 000 y 1 000 000 de años,
 * la estimación p̂ se mantiene cerca del valor exacto (el margen permitido se
 * hace más chico conforme hay más años simulados).
 */
static void test_convergence_with_more_samples(void)
{
    const int checkpoints[] = {1000, 10000, 100000, 1000000};
    const double rate = 0.1;
    const double exact = 1 - exp(-rate);
    srand(67890);
    int successes = 0;
    int previous = 0;

    for (size_t i = 0; i < sizeof checkpoints / sizeof checkpoints[0]; i++) {
        int samples = checkpoints[i];
        /* Seguir simulando años hasta llegar al siguiente punto de control. */
        while (previous < samples) {
            successes += poisson_sample(rate) > 0;
            previous++;
        }
        double estimate = (double)successes / samples;
        double standard_error = sqrt(estimate * (1 - estimate) / samples);
        CHECK(fabs(estimate - exact) <= 4 * standard_error + 1.0 / samples);
    }
}

/*
 * Lectura del dataset y cálculo de λ = S / E con un archivo pequeño de prueba.
 * Columnas: id, siniestros, exposición, ..., edad (columna 6), ...
 */
static void test_dataset_rates(void)
{
    /* Crear un dataset de 6 pólizas inventadas. */
    const char *path = "test_age_risk_fixture.arff";
    FILE *fixture = fopen(path, "w");
    CHECK(fixture != NULL);
    if (!fixture)
        return;
    fputs("@relation test\n@data\n"
          "1,1,0.5,'D',5,0,20,50,'B12','Regular',1217,'R82'\n"
          "2,0,0.5,'D',5,0,22,50,'B12','Regular',1217,'R82'\n"
          "3,2,1.0,'D',5,0,25,50,'B12','Regular',1217,'R82'\n"
          "4,4,1.0,'D',5,0,17,50,'B12','Regular',1217,'R82'\n"
          "5,4,0.0,'D',5,0,23,50,'B12','Regular',1217,'R82'\n"
          "6,9,1.5,'D',5,0,31,50,'B12','Regular',1217,'R82'\n", fixture);
    fclose(fixture);

    /* Archivos temporales donde run_analysis escribe la tabla y los errores. */
    FILE *output = tmpfile();
    FILE *errors = tmpfile();
    CHECK(output != NULL && errors != NULL);
    if (!output || !errors) {
        if (output)
            fclose(output);
        if (errors)
            fclose(errors);
        remove(path);
        return;
    }

    /* Correr el análisis (edad 22, 100 000 años, semilla 42) y leer la tabla. */
    CHECK(run_analysis(path, 22, 100000, 42, output, errors));
    rewind(output);
    char result[4096] = {0};
    size_t size = fread(result, 1, sizeof result - 1, output);
    result[size] = '\0';
    /* Grupo 20-24: 2 pólizas, 1 siniestro en 1 año -> λ = 1, P = 1 - e^(-1) = 0.632121.
       Además es el grupo de la edad elegida (22), así que su fila termina en 1. */
    char *selected_row = strstr(result, "20-24,22.0,2,1,1.000000,1.000000,0.632121,");
    CHECK(selected_row != NULL);
    CHECK(selected_row && strstr(selected_row, ",1\n") != NULL);
    /* Grupo 25-29: 2 siniestros en 1 año -> λ = 2, P = 1 - e^(-2) = 0.864665. */
    CHECK(strstr(result, "25-29,27.0,1,2,1.000000,2.000000,0.864665,") != NULL);
    /* Póliza con 9 siniestros y 1.5 años: tasa = 9 / 1.5 = 6. */
    CHECK(strstr(result, "30-34,32.0,1,9,1.500000,6.000000,") != NULL);
    /* Edad fuera de rango (17) y exposición 0 se descartan. */
    CHECK(strstr(result, "18-19") == NULL);

    /* Limpiar: cerrar archivos y borrar el dataset de prueba. */
    fclose(output);
    fclose(errors);
    remove(path);
}

/* Corre todas las pruebas; devuelve 0 si todas pasaron. */
int main(void)
{
    test_age_groups();
    test_poisson_simulation();
    test_convergence_with_more_samples();
    test_dataset_rates();
    printf("%s (%d fallas)\n", failures ? "Pruebas fallidas" : "Todas las pruebas pasaron",
           failures);
    return failures ? 1 : 0;
}
