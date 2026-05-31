#include <iostream>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/select.h>
#include <cstdlib>
#include <cstring>
#include <csignal>
int f(int x) {
    //return x + 1;
    return 0;
}

int g(int x) {
    while (1) {
        sleep(1);
    }
    return x * 2;
}

void child_process(int (*func)(int), int in_fd, int out_fd) {
    int x;
    if (read(in_fd, &x, sizeof(x)) != sizeof(x)) {
        exit(1);
    }
    int result = func(x);
    write(out_fd, &result, sizeof(result));
    exit(0);
}

int main() {
    int x;
    std::cout << "Enter x: " << std::flush;
    std::cin >> x;

    int pipe_f[2], pipe_g[2];
    int in_f[2], in_g[2];
    if (pipe(pipe_f) == -1 || pipe(pipe_g) == -1 ||
        pipe(in_f) == -1 || pipe(in_g) == -1) {
        perror("pipe");
        return 1;
    }

    pid_t pid_f = fork();
    if (pid_f == 0) {
        close(pipe_f[0]); close(pipe_g[0]); close(pipe_g[1]);
        close(in_f[1]); close(in_g[0]); close(in_g[1]);
        dup2(in_f[0], STDIN_FILENO);
        dup2(pipe_f[1], STDOUT_FILENO);
        int val;
        read(STDIN_FILENO, &val, sizeof(val));
        int r = f(val);
        write(STDOUT_FILENO, &r, sizeof(r));
        exit(0);
    }

    pid_t pid_g = fork();
    if (pid_g == 0) {
        close(pipe_g[0]); close(pipe_f[0]); close(pipe_f[1]);
        close(in_g[1]); close(in_f[0]); close(in_f[1]);
        dup2(in_g[0], STDIN_FILENO);
        dup2(pipe_g[1], STDOUT_FILENO);
        int val;
        read(STDIN_FILENO, &val, sizeof(val));
        int r = g(val);
        write(STDOUT_FILENO, &r, sizeof(r));
        exit(0);
    }

    close(pipe_f[1]); close(pipe_g[1]);
    close(in_f[0]); close(in_g[0]);

    write(in_f[1], &x, sizeof(x));
    write(in_g[1], &x, sizeof(x));
    close(in_f[1]); close(in_g[1]);

    bool got_f = false, got_g = false;
    int res_f = 0, res_g = 0;
    bool done = false;
    int result = 0;
    bool ask_again = true;

    while (!done) {
        fd_set set;
        FD_ZERO(&set);
        int maxfd = 0;
        if (!got_f) { FD_SET(pipe_f[0], &set); if (pipe_f[0] > maxfd) maxfd = pipe_f[0]; }
        if (!got_g) { FD_SET(pipe_g[0], &set); if (pipe_g[0] > maxfd) maxfd = pipe_g[0]; }

        struct timeval tv;
        tv.tv_sec = 10;
        tv.tv_usec = 0;

        int rv = select(maxfd + 1, &set, NULL, NULL, &tv);

        if (rv == 0) {
            if (ask_again) {
                std::cout << "\nTimeout: computation not finished.\n";
                std::cout << "1) continue\n2) stop\n3) continue without asking\nChoice: " << std::flush;
                int choice;
                std::cin >> choice;
                if (choice == 2) {
                    std::cout << "Stopped by user.\n";
                    kill(pid_f, SIGKILL);
                    kill(pid_g, SIGKILL);
                    done = true;
                    break;
                } else if (choice == 3) {
                    ask_again = false;
                }
            }
            continue;
        }

        if (!got_f && FD_ISSET(pipe_f[0], &set)) {
            if (read(pipe_f[0], &res_f, sizeof(res_f)) == sizeof(res_f)) {
                got_f = true;
                std::cout << "f(x) = " << res_f << "\n";
                if (res_f == 0) {
                    result = 0;
                    std::cout << "f(x) == 0, result = 0 (lazy evaluation)\n";
                    done = true;
                }
            }
        }
        if (!got_g && FD_ISSET(pipe_g[0], &set)) {
            if (read(pipe_g[0], &res_g, sizeof(res_g)) == sizeof(res_g)) {
                got_g = true;
                std::cout << "g(x) = " << res_g << "\n";
                if (res_g == 0) {
                    result = 0;
                    std::cout << "g(x) == 0, result = 0 (lazy evaluation)\n";
                    done = true;
                }
            }
        }

        if (!done && got_f && got_g) {
            result = res_f * res_g;
            done = true;
        }
    }

    kill(pid_f, SIGKILL);
    kill(pid_g, SIGKILL);
    waitpid(pid_f, NULL, 0);
    waitpid(pid_g, NULL, 0);


    std::cout << "Result f(x) * g(x) = " << result << "\n";
    return 0;
}

