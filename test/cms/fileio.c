#include <stdio.h>
#include <string.h>

#define SPEC "TEST DATA A1 F 80"

static const char *const lines[3] = {
    "first line",
    "second line",
    "third line"
};

static int write_lines(void)
{
    FILE *f;
    int i;
    int rc = 0;

    f = fopen(SPEC, "w");
    if (f == NULL) {
        printf("fopen w failed\n");
        return 8;
    }
    for (i = 0; i < 3 && rc == 0; i++) {
        if (fprintf(f, "%s\n", lines[i]) < 0) {
            printf("write %d failed\n", i);
            rc = 8;
        }
    }
    if (fclose(f) != 0 && rc == 0) {
        printf("fclose w failed\n");
        rc = 8;
    }
    return rc;
}

static int read_lines(void)
{
    char buf[128];
    char *nl;
    FILE *f;
    int i;
    int rc = 0;

    f = fopen(SPEC, "r");
    if (f == NULL) {
        printf("fopen r failed\n");
        return 8;
    }
    for (i = 0; i < 3 && rc == 0; i++) {
        if (fgets(buf, sizeof buf, f) == NULL) {
            printf("read %d failed\n", i);
            rc = 8;
            break;
        }
        nl = strchr(buf, '\n');
        if (nl != NULL) {
            *nl = '\0';
        }
        if (strcmp(buf, lines[i]) != 0) {
            printf("line %d differs: '%s'\n", i, buf);
            rc = 8;
        }
    }
    if (rc == 0 && fgets(buf, sizeof buf, f) != NULL) {
        printf("extra data after line 3\n");
        rc = 8;
    }
    if (fclose(f) != 0 && rc == 0) {
        printf("fclose r failed\n");
        rc = 8;
    }
    return rc;
}

int main(void)
{
    int rc = write_lines();

    if (rc == 0) {
        rc = read_lines();
    }
    if (rc == 0) {
        printf("fileio ok: 3 lines written and read back\n");
    }
    return rc;
}
