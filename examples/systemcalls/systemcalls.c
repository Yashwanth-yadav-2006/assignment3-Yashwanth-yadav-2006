#include "systemcalls.h"
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <stdlib.h>
#include <errno.h>

bool do_system(const char *cmd)
{
    int ret = system(cmd);

    if (ret == -1)
        return false;

    return WIFEXITED(ret) && WEXITSTATUS(ret) == 0;
}

bool do_exec(int count, ...)
{
    va_list args;
    char *command[count + 1];

    va_start(args, count);

    for (int i = 0; i < count; i++)
        command[i] = va_arg(args, char *);

    command[count] = NULL;
    va_end(args);

    pid_t pid = fork();

    if (pid == -1)
        return false;

    if (pid == 0) {
        execv(command[0], command);
        _exit(127);
    }

    int status;
    pid_t result;

    do {
        result = waitpid(pid, &status, 0);
    } while (result == -1 && errno == EINTR);

    if (result == -1)
        return false;

    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

bool do_exec_redirect(const char *outputfile, int count, ...)
{
    va_list args;
    char *command[count + 1];

    va_start(args, count);

    for (int i = 0; i < count; i++)
        command[i] = va_arg(args, char *);

    command[count] = NULL;
    va_end(args);

    pid_t pid = fork();

    if (pid == -1)
        return false;

    if (pid == 0) {
        int fd = open(outputfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);

        if (fd == -1)
            _exit(127);

        if (dup2(fd, STDOUT_FILENO) == -1) {
            close(fd);
            _exit(127);
        }

        close(fd);

        execv(command[0], command);
        _exit(127);
    }

    int status;
    pid_t result;

    do {
        result = waitpid(pid, &status, 0);
    } while (result == -1 && errno == EINTR);

    if (result == -1)
        return false;

    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}
