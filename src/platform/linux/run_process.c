#include "platform/process.h"

#include <errno.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

static bool redirect(const char *path, int descriptor, int flags) {
    if (path == NULL) {
        return true;
    }
    int file = open(path, flags, 0600);
    if (file < 0) {
        return false;
    }
    if (file == descriptor) {
        return true;
    }
    int result = dup2(file, descriptor);
    int error = errno;
    close(file);
    errno = error;
    return result >= 0;
}

static uintptr_t start_redirected(const char *const *arguments, const char *directory, const char *input, const char *output) {
    int report[2];
    if (pipe(report) != 0) {
        return 0;
    }
    fcntl(report[1], F_SETFD, FD_CLOEXEC);
    pid_t child = fork();
    if (child < 0) {
        close(report[0]);
        close(report[1]);
        return 0;
    }
    if (child == 0) {
        close(report[0]);
        if (redirect(input, STDIN_FILENO, O_RDONLY) &&
            redirect(output, STDOUT_FILENO, O_WRONLY | O_CREAT | O_EXCL) &&
            (directory == NULL || chdir(directory) == 0)) {
            execv(arguments[0], (char *const *)arguments);
        }
        int error = errno;
        ssize_t written = write(report[1], &error, sizeof error);
        _exit(written == (ssize_t)sizeof error ? 127 : 126);
    }
    close(report[1]);
    int error = 0;
    ssize_t received;
    do {
        received = read(report[0], &error, sizeof error);
    } while (received < 0 && errno == EINTR);
    close(report[0]);
    if (received != 0) {
        finish_process((uintptr_t)child);
        return 0;
    }
    return (uintptr_t)child;
}

uintptr_t start_process(const char *const *arguments, const char *directory) {
    return start_redirected(arguments, directory, NULL, NULL);
}

int finish_process(uintptr_t process) {
    if (process == 0) {
        return -1;
    }
    int status = 0;
    pid_t waited;
    do {
        waited = waitpid((pid_t)process, &status, 0);
    } while (waited < 0 && errno == EINTR);
    if (waited < 0) {
        return -1;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

int process_worker_count(void) {
    long processors = sysconf(_SC_NPROCESSORS_ONLN);
    return processors > 0 && processors <= 64 ? (int)processors : processors > 64 ? 64 : 1;
}

int run_process(const char *const *arguments, const char *directory) {
    return finish_process(start_redirected(arguments, directory, NULL, NULL));
}

int run_process_with_input(const char *const *arguments, const char *directory, const char *input) {
    return finish_process(start_redirected(arguments, directory, input, NULL));
}

int run_process_output(const char *const *arguments, const char *directory, const char *output) {
    return finish_process(start_redirected(arguments, directory, NULL, output));
}
