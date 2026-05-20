#include <stdio.h>
#include <string.h>
#include <winsock2.h>
#include <process.h>

#pragma comment(lib, "ws2_32.lib")

#define PORT 8081
#define MAX_ITEMS 100
// Separate filename to prevent conflict
#define DB_FILE "replica_database.txt" 

typedef struct {
    char key[50];
    char value[100];
} KVStore;

KVStore db[MAX_ITEMS];
int count = 0;

// ---------- LOAD ----------
void load() {
    FILE *f = fopen(DB_FILE, "r");
    if (!f) {
        printf("[ERROR] %s not found.\n", DB_FILE);
        return;
    }

    count = 0;
    while (count < MAX_ITEMS &&
           fscanf(f, "%49s %99s", db[count].key, db[count].value) == 2) {
        count++;
    }
    fclose(f);
    printf("[REPLICA] Database loaded: %d items.\n", count);
}

// ---------- SAVE ----------
void save() {
    FILE *f = fopen(DB_FILE, "w");
    if (f == NULL) {
        printf("[ERROR] Could not write to file: %s\n", DB_FILE);
        return;
    }

    for (int i = 0; i < count; i++) {
        fprintf(f, "%s %s\n", db[i].key, db[i].value);
    }

    fflush(f);
    fclose(f);
}

// ---------- CLIENT HANDLER ----------
unsigned __stdcall client(void *data) {
    SOCKET c = (SOCKET)data;
    char buf[1024], res[1024];

    while (1) {
        memset(buf, 0, sizeof(buf));
        memset(res, 0, sizeof(res));

        int r = recv(c, buf, sizeof(buf) - 1, 0);
        if (r <= 0) break;

        // Cleanup: remove \r \n characters
        buf[strcspn(buf, "\r\n")] = 0;

        char cmd[20] = {0}, key[50] = {0}, val[100] = {0};
        int args = sscanf(buf, "%s %s %s", cmd, key, val);

        if (strcmp(cmd, "AUTH") == 0) {
            sprintf(res, "OK\n");
        }
        else if (strcmp(cmd, "SET") == 0) {
            if (args < 3) {
                sprintf(res, "ERR: MISSING VALUE\n");
            } else {
                int found = 0;
                for (int i = 0; i < count; i++) {
                    if (strcmp(db[i].key, key) == 0) {
                        strcpy(db[i].value, val);
                        found = 1;
                        break;
                    }
                }

                if (!found && count < MAX_ITEMS) {
                    strcpy(db[count].key, key);
                    strcpy(db[count].value, val);
                    count++;
                }

                save(); // Write to disk permanently
                sprintf(res, "OK\n");
                printf("[REPLICA SYNC] Processed: %s = %s\n", key, val);
            }
        }
        else if (strcmp(cmd, "GET") == 0) {
            int found = 0;
            for (int i = 0; i < count; i++) {
                if (strcmp(db[i].key, key) == 0) {
                    sprintf(res, "VALUE: %s\n", db[i].value);
                    found = 1;
                    break;
                }
            }
            if (!found) {
                sprintf(res, "ERR: NOT FOUND\n");
            }
        }
        else {
            sprintf(res, "ERR: UNKNOWN COMMAND\n");
        }

        send(c, res, (int)strlen(res), 0);
    }

    closesocket(c);
    return 0;
}

// ---------- MAIN ----------
int main() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    load(); // Load data from disk on startup

    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);

    struct sockaddr_in a;
    a.sin_family = AF_INET;
    a.sin_port = htons(PORT);
    a.sin_addr.s_addr = INADDR_ANY;

    if (bind(s, (struct sockaddr*)&a, sizeof(a)) == SOCKET_ERROR) {
        printf("[REPLICA] Bind failed! Port %d might be busy.\n", PORT);
        return 1;
    }

    listen(s, 5);
    printf("REPLICA READY ON PORT %d\n", PORT);

    while (1) {
        SOCKET c = accept(s, NULL, NULL);
        if (c != INVALID_SOCKET) {
            _beginthreadex(NULL, 0, client, (void*)c, 0, NULL);
        }
    }

    WSACleanup();
    return 0;
}