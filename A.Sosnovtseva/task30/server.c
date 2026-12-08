#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "./task30.sock"

static int print_uppercase(int client_fd)
{
    unsigned char buffer[1024];

    for (;;) {
        ssize_t count = read(client_fd, buffer, sizeof(buffer));

        // клиент закрыл соединение
        if (count == 0) {
            break;
        }

        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }

            perror("read");
            return EXIT_FAILURE;
        }

        for (ssize_t i = 0; i < count; ++i) {
            buffer[i] = (unsigned char)toupper(buffer[i]);
        }

        if (fwrite(buffer, 1, (size_t)count, stdout) != (size_t)count) {
            perror("fwrite");
            return EXIT_FAILURE;
        }
    }

    if (fflush(stdout) == EOF) {
        perror("fflush");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

int main(void)
{
    struct sockaddr_un address = {0};
    address.sun_family = AF_UNIX;
    snprintf(address.sun_path, sizeof(address.sun_path), "%s", SOCKET_PATH);

    int server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    // связываем сокет с путём в текущей папке
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror("bind");
        close(server_fd);
        return EXIT_FAILURE;
    }

    int result = EXIT_FAILURE;

    if (listen(server_fd, 1) == -1) {
        perror("listen");
    } else {
        // принимаем одного клиента
        int client_fd;
        do {
            client_fd = accept(server_fd, NULL, NULL);
        } while (client_fd == -1 && errno == EINTR);

        if (client_fd == -1) {
            perror("accept");
        } else {
            result = print_uppercase(client_fd);
            close(client_fd);
        }
    }

    close(server_fd);

    if (unlink(SOCKET_PATH) == -1) {
        perror("unlink");
        return EXIT_FAILURE;
    }

    return result;
}