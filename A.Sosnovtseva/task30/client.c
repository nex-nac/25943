#define _POSIX_C_SOURCE 200809L
#ifdef __sun
#define __EXTENSIONS__
#endif

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <termios.h>
#include <unistd.h>

#define SOCKET_PATH "./task30.sock"
#define BUFFER_SIZE 1024

static volatile sig_atomic_t stop_requested = 0;

static void stop_client(int signal_number)
{
    (void)signal_number;
    stop_requested = 1;
}

// отправляем всю строку, даже если write записал только часть
static int send_text(int fd, const char *text, size_t length)
{
    while (length > 0) {
        ssize_t sent = write(fd, text, length);

        if (sent < 0 && errno == EINTR && !stop_requested) {
            continue;
        }

        if (sent <= 0) {
            if (sent == 0) {
                errno = EIO;
            }
            return -1;
        }

        text += sent;
        length -= (size_t)sent;
    }

    return 0;
}

static int read_and_send_lines(int fd)
{
    char line[BUFFER_SIZE];
    size_t length = 0;
    int escape = 0;

    while (!stop_requested) {
        unsigned char key;
        ssize_t count = read(STDIN_FILENO, &key, 1);

        if (count == -1) {
            if (errno == EINTR) {
                continue;
            }

            perror("read");
            return EXIT_FAILURE;
        }

        // с vmin = 0 нулевой результат означает паузу во вводе
        if (count == 0) {
            escape = 0;
            continue;
        }

        // пропускаем последовательности стрелок вида esc [ a и esc o a
        if (key == 27) {
            escape = 1;
            continue;
        }

        if (escape == 1) {
            escape = (key == '[' || key == 'O') ? 2 : 0;
            if (escape == 2) {
                continue;
            }
        } else if (escape == 2) {
            if (key >= 0x40 && key <= 0x7e) {
                escape = 0;
            }
            continue;
        }

        if (key == 4 && length == 0) {
            break;
        }

        if (key == 127 || key == 8) {
            if (length > 0) {
                --length;
                fputs("\b \b", stdout);
                fflush(stdout);
            }
            continue;
        }

        if (key == '\n' || key == '\r') {
            line[length++] = '\n';
            putchar('\n');
            fflush(stdout);

            if (send_text(fd, line, length) == -1) {
                if (!stop_requested) {
                    perror("write");
                }
                return EXIT_FAILURE;
            }

            length = 0;
            continue;
        }

        // оставляем один байт для перевода строки
        if (key >= 32 && key <= 126 && length < sizeof(line) - 1) {
            line[length++] = (char)key;
            putchar(key);
            fflush(stdout);
        }
    }

    return EXIT_SUCCESS;
}

int main(void)
{
    struct sockaddr_un address = {0};
    address.sun_family = AF_UNIX;
    snprintf(address.sun_path, sizeof(address.sun_path), "%s", SOCKET_PATH);

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    if (connect(fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror("connect");
        close(fd);
        return EXIT_FAILURE;
    }

    struct termios original;
    if (tcgetattr(STDIN_FILENO, &original) == -1) {
        perror("tcgetattr");
        close(fd);
        return EXIT_FAILURE;
    }

    struct sigaction action = {0};
    sigemptyset(&action.sa_mask);
    action.sa_handler = stop_client;

    if (sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGTERM, &action, NULL) == -1) {
        perror("sigaction");
        close(fd);
        return EXIT_FAILURE;
    }

    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        close(fd);
        return EXIT_FAILURE;
    }

    // читаем по одному символу и сами решаем, что показать
    struct termios settings = original;
    settings.c_lflag &= ~(ICANON | ECHO);
    settings.c_cc[VMIN] = 0;
    settings.c_cc[VTIME] = 2;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &settings) == -1) {
        perror("tcsetattr");
        close(fd);
        return EXIT_FAILURE;
    }

    puts("Enter text (Ctrl+D on an empty line to exit):");
    fflush(stdout);

    int result = read_and_send_lines(fd);

    if (tcsetattr(STDIN_FILENO, TCSANOW, &original) == -1) {
        perror("tcsetattr");
        result = EXIT_FAILURE;
    }

    close(fd);
    return result;
}