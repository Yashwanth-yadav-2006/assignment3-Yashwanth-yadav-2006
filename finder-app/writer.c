#include <stdio.h>
#include <syslog.h>

int main(int argc, char *argv[])
{
    FILE *file;

    openlog("writer", LOG_PID, LOG_USER);

    if (argc != 3) {
        syslog(LOG_ERR, "Invalid number of arguments");
        closelog();
        return 1;
    }

    file = fopen(argv[1], "w");

    if (file == NULL) {
        syslog(LOG_ERR, "Error opening file");
        closelog();
        return 1;
    }

    if (fprintf(file, "%s", argv[2]) < 0) {
        syslog(LOG_ERR, "Error writing to file");
        fclose(file);
        closelog();
        return 1;
    }

    fclose(file);

    syslog(LOG_DEBUG, "Writing %s to %s", argv[2], argv[1]);

    closelog();
    return 0;
}
