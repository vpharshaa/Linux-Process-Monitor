#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <string.h>

void list_processes() {
    struct dirent *de;
    DIR *dr = opendir("/proc");
    if (!dr) {
        perror("Could not open /proc");
        return;
    }

    printf("%-8s %-25s\n", "PID", "Process Name");

    while ((de = readdir(dr)) != NULL) {
        // Only numeric directories are PIDs
        int pid = atoi(de->d_name);
        if (pid <= 0)
            continue;

        char path[64], name[256];
        snprintf(path, sizeof(path), "/proc/%d/comm", pid);

        FILE *f = fopen(path, "r");
        if (f) {
            if (fgets(name, sizeof(name), f)) {
                // Remove newline character
                name[strcspn(name, "\n")] = 0;
                printf("%-8d %-25s\n", pid, name);
            }
            fclose(f);
        }
    }

    closedir(dr);
}

int main() {
    list_processes();
    return 0;
}
