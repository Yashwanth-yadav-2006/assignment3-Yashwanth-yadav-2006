#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <syslog.h>
#include <unistd.h>

#define PORT_STR "9000"
#define BACKLOG 10
#define DATA_FILE "/var/tmp/aesdsocketdata"
#define IO_BUF_SIZE 4096

static volatile sig_atomic_t exit_requested = 0;

static void signal_handler(int signo)
{
    (void)signo;
    exit_requested = 1;
}

static int setup_signals(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGINT, &sa, NULL) == -1) {
        syslog(LOG_ERR, "sigaction(SIGINT) failed: %s", strerror(errno));
        return -1;
    }
    if (sigaction(SIGTERM, &sa, NULL) == -1) {
        syslog(LOG_ERR, "sigaction(SIGTERM) failed: %s", strerror(errno));
        return -1;
    }

    struct sigaction sa_pipe;
    memset(&sa_pipe, 0, sizeof(sa_pipe));
    sa_pipe.sa_handler = SIG_IGN;
    sigemptyset(&sa_pipe.sa_mask);
    if (sigaction(SIGPIPE, &sa_pipe, NULL) == -1) {
        syslog(LOG_ERR, "sigaction(SIGPIPE) failed: %s", strerror(errno));
        return -1;
    }

    return 0;
}

static int create_server_socket(void)
{
    struct addrinfo hints;
    struct addrinfo *res = NULL;
    struct addrinfo *rp = NULL;
    int server_fd = -1;
    int rc;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    rc = getaddrinfo(NULL, PORT_STR, &hints, &res);
    if (rc != 0) {
        syslog(LOG_ERR, "getaddrinfo failed: %s", gai_strerror(rc));
        return -1;
    }

    for (rp = res; rp != NULL; rp = rp->ai_next) {
        server_fd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (server_fd == -1) {
            continue;
        }

        int optval = 1;
        if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval)) == -1) {
            syslog(LOG_ERR, "setsockopt(SO_REUSEADDR) failed: %s", strerror(errno));
            close(server_fd);
            server_fd = -1;
            break;
        }

        if (bind(server_fd, rp->ai_addr, rp->ai_addrlen) == 0) {
            break;
        }

        syslog(LOG_ERR, "bind failed: %s", strerror(errno));
        close(server_fd);
        server_fd = -1;
    }

    freeaddrinfo(res);

    if (server_fd == -1) {
        return -1;
    }

    if (listen(server_fd, BACKLOG) == -1) {
        syslog(LOG_ERR, "listen failed: %s", strerror(errno));
        close(server_fd);
        return -1;
    }

    return server_fd;
}

static int daemonize(void)
{
    pid_t pid = fork();
    if (pid < 0) {
        syslog(LOG_ERR, "fork failed: %s", strerror(errno));
        return -1;
    }
    if (pid > 0) {
        return 1;
    }

    if (setsid() == -1) {
        syslog(LOG_ERR, "setsid failed: %s", strerror(errno));
        return -1;
    }

    if (chdir("/") == -1) {
        syslog(LOG_ERR, "chdir(/) failed: %s", strerror(errno));
        return -1;
    }

    int devnull = open("/dev/null", O_RDWR);
    if (devnull == -1) {
        syslog(LOG_ERR, "open(/dev/null) failed: %s", strerror(errno));
        return -1;
    }

    if (dup2(devnull, STDIN_FILENO) == -1 ||
        dup2(devnull, STDOUT_FILENO) == -1 ||
        dup2(devnull, STDERR_FILENO) == -1) {
        syslog(LOG_ERR, "dup2(/dev/null) failed: %s", strerror(errno));
        close(devnull);
        return -1;
    }

    if (devnull > STDERR_FILENO) {
        close(devnull);
    }

    return 0;
}

static int write_all(int fd, const char *buf, size_t len)
{
    size_t total = 0;
    while (total < len) {
        ssize_t n = write(fd, buf + total, len - total);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            syslog(LOG_ERR, "write failed: %s", strerror(errno));
            return -1;
        }
        total += (size_t)n;
    }
    return 0;
}

static int send_all(int sock_fd, const char *buf, size_t len)
{
    size_t total = 0;
    while (total < len) {
        ssize_t n = send(sock_fd, buf + total, len - total, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            syslog(LOG_ERR, "send failed: %s", strerror(errno));
            return -1;
        }
        total += (size_t)n;
    }
    return 0;
}

static int append_packet_and_send_file(int client_fd, const char *packet, size_t packet_len)
{
    int data_fd = open(DATA_FILE, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (data_fd == -1) {
        syslog(LOG_ERR, "open(%s) for write failed: %s", DATA_FILE, strerror(errno));
        return -1;
    }

    int rc = write_all(data_fd, packet, packet_len);
    if (close(data_fd) == -1) {
        syslog(LOG_ERR, "close(%s) after write failed: %s", DATA_FILE, strerror(errno));
        rc = -1;
    }
    if (rc != 0) {
        return -1;
    }

    data_fd = open(DATA_FILE, O_RDONLY);
    if (data_fd == -1) {
        syslog(LOG_ERR, "open(%s) for read failed: %s", DATA_FILE, strerror(errno));
        return -1;
    }

    char send_buf[IO_BUF_SIZE];
    ssize_t bytes_read;
    while ((bytes_read = read(data_fd, send_buf, sizeof(send_buf))) != 0) {
        if (bytes_read < 0) {
            if (errno == EINTR) {
                continue;
            }
            syslog(LOG_ERR, "read(%s) failed: %s", DATA_FILE, strerror(errno));
            rc = -1;
            break;
        }
        if (send_all(client_fd, send_buf, (size_t)bytes_read) != 0) {
            rc = -1;
            break;
        }
    }

    close(data_fd);
    return rc;
}

static void handle_client(int client_fd, const char *client_ip)
{
    char recv_buf[IO_BUF_SIZE];
    char *packet_buf = NULL;
    size_t packet_len = 0;
    size_t packet_cap = 0;

    syslog(LOG_INFO, "Accepted connection from %s", client_ip);

    while (!exit_requested) {
        ssize_t n = recv(client_fd, recv_buf, sizeof(recv_buf), 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            syslog(LOG_ERR, "recv failed: %s", strerror(errno));
            break;
        }
        if (n == 0) {
            break;
        }

        size_t needed = packet_len + (size_t)n;
        if (needed > packet_cap) {
            size_t new_cap = (packet_cap == 0) ? IO_BUF_SIZE : packet_cap;
            while (new_cap < needed) {
                if (new_cap > (size_t)-1 / 2) {
                    new_cap = needed;
                    break;
                }
                new_cap *= 2;
            }
            char *tmp = realloc(packet_buf, new_cap);
            if (tmp == NULL) {
                syslog(LOG_ERR, "realloc(%zu) failed; discarding packet", new_cap);
                free(packet_buf);
                packet_buf = NULL;
                packet_len = 0;
                packet_cap = 0;
                break;
            }
            packet_buf = tmp;
            packet_cap = new_cap;
        }

        memcpy(packet_buf + packet_len, recv_buf, (size_t)n);
        packet_len += (size_t)n;

        char *nl;
        bool io_error = false;
        while ((nl = memchr(packet_buf, '\n', packet_len)) != NULL) {
            size_t complete_len = (size_t)(nl - packet_buf) + 1;
            if (append_packet_and_send_file(client_fd, packet_buf, complete_len) != 0) {
                io_error = true;
                break;
            }
            size_t remaining = packet_len - complete_len;
            if (remaining > 0) {
                memmove(packet_buf, nl + 1, remaining);
            }
            packet_len = remaining;
        }

        if (io_error) {
            break;
        }
    }

    free(packet_buf);
    close(client_fd);
    syslog(LOG_INFO, "Closed connection from %s", client_ip);
}

int main(int argc, char *argv[])
{
    bool run_as_daemon = false;
    int opt;

    openlog("aesdsocket", LOG_PID, LOG_USER);

    while ((opt = getopt(argc, argv, "d")) != -1) {
        if (opt == 'd') {
            run_as_daemon = true;
        } else {
            syslog(LOG_ERR, "Usage: %s [-d]", argv[0]);
            closelog();
            return -1;
        }
    }

    if (setup_signals() != 0) {
        closelog();
        return -1;
    }

    int server_fd = create_server_socket();
    if (server_fd == -1) {
        closelog();
        return -1;
    }

    if (run_as_daemon) {
        int drc = daemonize();
        if (drc < 0) {
            close(server_fd);
            closelog();
            return -1;
        }
        if (drc > 0) {
            close(server_fd);
            closelog();
            return 0;
        }
    }

    while (!exit_requested) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        memset(&client_addr, 0, sizeof(client_addr));

        int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd == -1) {
            if (errno == EINTR) {
                if (exit_requested) {
                    break;
                }
                continue;
            }
            syslog(LOG_ERR, "accept failed: %s", strerror(errno));
            continue;
        }

        char client_ip[INET_ADDRSTRLEN];
        memset(client_ip, 0, sizeof(client_ip));
        if (inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip)) == NULL) {
            strncpy(client_ip, "unknown", sizeof(client_ip) - 1);
            client_ip[sizeof(client_ip) - 1] = '\0';
        }

        handle_client(client_fd, client_ip);
    }

    if (exit_requested) {
        syslog(LOG_INFO, "Caught signal, exiting");
    }

    close(server_fd);
    if (unlink(DATA_FILE) == -1 && errno != ENOENT) {
        syslog(LOG_ERR, "unlink(%s) failed: %s", DATA_FILE, strerror(errno));
    }
    closelog();
    return 0;
}
