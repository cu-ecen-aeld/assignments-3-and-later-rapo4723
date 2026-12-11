#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>

#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <syslog.h>

#define PORT 9000
#define DATAFILE "/var/tmp/aesdsocketdata"
#define BUFFER_SIZE 1024

/* Global flag set when SIGINT or SIGTERM is received */
volatile sig_atomic_t exit_requested = 0;

/* Signal handler */
void signal_handler(int signo)
{
    (void)signo;
    exit_requested = 1;
}

int main(int argc, char *argv[])
{
    int server_fd;
    struct sockaddr_in serv_addr;
    int daemon_mode = 0;

/* Check for daemon mode argument */
if ((argc == 2) &&
    (strcmp(argv[1], "-d") == 0))
{
    daemon_mode = 1;
}

    /* Configure signal handling */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signal_handler;

    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    /* Open connection to syslog */
    openlog("aesdsocket", LOG_PID, LOG_USER);

    /* Create a TCP socket using IPv4 */
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1)
    {
        perror("socket");
        closelog();
        return -1;
    }

    /* Initialize server address structure */
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = INADDR_ANY;
    serv_addr.sin_port = htons(PORT);

    /* Bind socket to port 9000 */
    if (bind(server_fd,
             (struct sockaddr *)&serv_addr,
             sizeof(serv_addr)) == -1)
    {
        perror("bind");
        close(server_fd);
        closelog();
        return -1;
    }

    /* Put socket into ing mode */
    if (listen(server_fd, 5) == -1)
    {
        perror("listen");
        close(server_fd);
        closelog();
        return -1;
    }
    /* Daemon mode:
 * Fork only after socket setup succeeds
 */
if (daemon_mode)
{
    pid_t pid = fork();

    if (pid < 0)
    {
        perror("fork");
        close(server_fd);
        closelog();
        return -1;
    }

    /* Parent exits */
    if (pid > 0)
    {
        exit(EXIT_SUCCESS);
    }

    /* Child becomes session leader */
    if (setsid() == -1)
    {
        perror("setsid");
        close(server_fd);
        closelog();
        return -1;
    }

    /* Run from root directory */
    if (chdir("/") == -1)
    {
        perror("chdir");
        close(server_fd);
        closelog();
        return -1;
    }

    /* Close standard streams */
    close(STDIN_FILENO);
    close(STDOUT_FILENO);
    close(STDERR_FILENO);
}

if (!daemon_mode)
{
    printf("Listening on port %d\n", PORT);
}

    while (!exit_requested)
    {
        int client_fd;

        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);

        char client_ip[INET_ADDRSTRLEN];

        client_fd = accept(server_fd,
                           (struct sockaddr *)&client_addr,
                           &client_len);

        if (client_fd == -1)
        {
            if ((errno == EINTR) && exit_requested)
            {
                break;
            }

            perror("accept");
            continue;
        }

        inet_ntop(AF_INET,
                  &client_addr.sin_addr,
                  client_ip,
                  sizeof(client_ip));

        syslog(LOG_DEBUG,
               "Accepted connection from %s",
               client_ip);

        if (!daemon_mode)
{
    printf("Connection accepted from %s\n", client_ip);
}

        /* Assignment 5 dynamic packet handling */

        char recv_buffer[BUFFER_SIZE];
        ssize_t bytes_received;

        char *packet_buffer = NULL;
        size_t packet_size = 0;

        while (1)
        {
            bytes_received = recv(client_fd,
                                  recv_buffer,
                                  BUFFER_SIZE,
                                  0);

            if (bytes_received <= 0)
            {
                break;
            }

            char *new_buffer =
                realloc(packet_buffer,
                        packet_size + bytes_received);

            if (new_buffer == NULL)
            {
                perror("realloc");
                free(packet_buffer);
                packet_buffer = NULL;
                break;
            }

            packet_buffer = new_buffer;

            memcpy(packet_buffer + packet_size,
                   recv_buffer,
                   bytes_received);

            packet_size += bytes_received;

            /* Packet complete when newline is received */
            if (memchr(recv_buffer,
                       '\n',
                       bytes_received) != NULL)
            {
                break;
            }
        }

        if ((packet_buffer != NULL) &&
            (packet_size > 0))
        {
            FILE *fp = fopen(DATAFILE, "a");

            if (fp != NULL)
            {
                fwrite(packet_buffer,
                       1,
                       packet_size,
                       fp);

                fclose(fp);
            }

            fp = fopen(DATAFILE, "r");

            if (fp != NULL)
            {
                size_t bytes_read;
                char send_buffer[BUFFER_SIZE];

                while ((bytes_read =
                        fread(send_buffer,
                              1,
                              BUFFER_SIZE,
                              fp)) > 0)
                {
                    send(client_fd,
                         send_buffer,
                         bytes_read,
                         0);
                }

                fclose(fp);
            }
        }

        free(packet_buffer);

        close(client_fd);

        syslog(LOG_DEBUG,
               "Closed connection from %s",
               client_ip);
    }

    syslog(LOG_DEBUG,
           "Caught signal, exiting");

    close(server_fd);

    remove(DATAFILE);

    closelog();

    return 0;
}
