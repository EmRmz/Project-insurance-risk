/* Pruebas de age_risk.c (make test). Se incluye el .c para probar también funciones internas. */
#define AGE_RISK_NO_MAIN
#include "../src/age_risk.c"

static int failures;

#define CHECK(condition)                                                        \
    do {                                                                         \
        if (!(condition)) {                                                      \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition);        \
            failures++;                                                         \
        }                                                                        \
    } while (0)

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

/* Knuth: la media simulada debe ser ≈ λ y la proporción de años con siniestro ≈ 1 - e^(-λ). */
static void test_poisson_simulation(void)
{
    const int trials = 200000;
    const double rate = 0.1;
    srand(12345);
    int years_with_claim = 0;
    long total_claims = 0;
    for (int i = 0; i < trials; i++) {
        int claims = poisson_sample(rate);
        total_claims += claims;
        years_with_claim += claims > 0;
    }
    double observed = (double)years_with_claim / trials;
    CHECK(fabs((double)total_claims / trials - rate) < 0.004);
    CHECK(fabs(observed - (1 - exp(-rate))) < 0.005);
}

/* Monte Carlo converge al valor exacto conforme aumentan las muestras. */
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
        while (previous < samples) {
            successes += poisson_sample(rate) > 0;
            previous++;
        }
        double estimate = (double)successes / samples;
        double standard_error = sqrt(estimate * (1 - estimate) / samples);
        CHECK(fabs(estimate - exact) <= 4 * standard_error + 1.0 / samples);
    }
}

/* Dataset de prueba. Con all_groups = 0 solo tiene los grupos 18-19 y 20-24. */
static int write_fixture(const char *path, int all_groups)
{
    static const int FIRST_AGES[AGE_GROUPS] = {18, 20, 25, 30, 35, 40, 45, 50,
                                               55, 60, 65, 70, 75, 80, 85, 90};
    FILE *fixture = fopen(path, "w");
    if (!fixture)
        return 0;
    fputs("@relation test\n@data\n", fixture);
    fputs("1,1,2.0,'D',5,0,18,50,'B12','Regular',1217,'R82'\n", fixture);  /* 18-19: λ = 1/2 */
    fputs("2,1,10.0,'D',5,0,22,50,'B12','Regular',1217,'R82'\n", fixture); /* 20-24: λ = 1/10 */
    fputs("3,4,1.0,'D',5,0,17,50,'B12','Regular',1217,'R82'\n", fixture);  /* edad 17: se descarta */
    fputs("4,4,0.0,'D',5,0,23,50,'B12','Regular',1217,'R82'\n", fixture);  /* exposición 0: se descarta */
    /* Resto de los grupos: λ = 0. */
    for (int g = 2; all_groups && g < AGE_GROUPS; g++)
        fprintf(fixture, "%d,0,1.0,'D',5,0,%d,50,'B12','Regular',1217,'R82'\n",
                10 + g, FIRST_AGES[g]);
    fclose(fixture);
    return 1;
}

/* Acumulado exacto esperado: 0.5 (18), 1.0 (19), 1.1 (20), ..., 1.5 (24 en adelante). */
static void test_dynamic_simulation(void)
{
    const char *path = "test_age_risk_fixture.arff";
    CHECK(write_fixture(path, 1));

    FILE *output = tmpfile();
    FILE *errors = tmpfile();
    CHECK(output != NULL && errors != NULL);
    if (!output || !errors) {
        remove(path);
        return;
    }

    CHECK(run_analysis(path, 22, 100000, 42, output, errors));
    rewind(output);
    char result[8192] = {0};
    size_t size = fread(result, 1, sizeof result - 1, output);
    result[size] = '\0';

    CHECK(strstr(result, "\n18,18-19,0.500000,0.500000,") != NULL);
    CHECK(strstr(result, "\n19,18-19,0.500000,1.000000,") != NULL);
    CHECK(strstr(result, "\n24,20-24,0.100000,1.500000,") != NULL);
    CHECK(strstr(result, "\n100,90+,0.000000,1.500000,") != NULL);

    /* La edad elegida (22) se marca con 1 al final de su fila. */
    char *selected = strstr(result, "\n22,20-24,0.100000,1.300000,");
    CHECK(selected != NULL);
    if (selected) {
        char *end = strchr(selected + 1, '\n');
        CHECK(end != NULL && end[-1] == '1');
    }

    /* Monte Carlo a los 100 años ≈ 1.5. */
    char *last = strstr(result, "\n100,90+,");
    double rate = 0, exact = 0, mc = 0;
    CHECK(last != NULL && sscanf(last, "\n100,90+,%lf,%lf,%lf", &rate, &exact, &mc) == 3);
    CHECK(fabs(mc - exact) < 0.02);

    fclose(output);
    fclose(errors);
    remove(path);
}

/* Sin pólizas en un grupo no hay λ: debe dar error. */
static void test_missing_group(void)
{
    const char *path = "test_age_risk_fixture.arff";
    CHECK(write_fixture(path, 0));
    FILE *output = tmpfile();
    FILE *errors = tmpfile();
    CHECK(output != NULL && errors != NULL);
    if (output && errors)
        CHECK(run_analysis(path, 30, 100, 42, output, errors) == 0);
    if (output)
        fclose(output);
    if (errors)
        fclose(errors);
    remove(path);
}

int main(void)
{
    test_age_groups();
    test_poisson_simulation();
    test_convergence_with_more_samples();
    test_dynamic_simulation();
    test_missing_group();
    printf("%s (%d fallas)\n", failures ? "Pruebas fallidas" : "Todas las pruebas pasaron",
           failures);
    return failures ? 1 : 0;
}
