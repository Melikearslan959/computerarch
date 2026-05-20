#include <stdio.h>
#include <string.h>
#include <winsock2.h>
#include <process.h>
#include <time.h>

#pragma comment(lib, "ws2_32.lib")

#define PORT 8080
#define REPLICA_PORT 8081
#define MAX_ITEMS 100
#define DB_FILE "database.txt"

typedef struct {
    char key[50];
    char value[100];
} KVStore;

KVStore db[MAX_ITEMS];
int count = 0;

// ---------- PERSISTENCE (Data Storage Logic) ----------

void save_snapshot() {
    FILE *f = fopen(DB_FILE, "w"); // Overwrites the file on every SET operation
    if (f == NULL) return;

    for (int i = 0; i < count; i++) {
        fprintf(f, "%s %s\n", db[i].key, db[i].value);
    }
    fclose(f);
}

void load_snapshot() {
    FILE *f = fopen(DB_FILE, "r");
    if (f == NULL) return;

    count = 0;
    while (count < MAX_ITEMS && fscanf(f, "%s %s", db[count].key, db[count].value) == 2) {
        count++;
    }
    fclose(f);
    printf("[LOAD] Database loaded. Current items: %d\n", count);
}

// ---------- PERFORMANCE MONITORING ----------
FILE *perf_file = NULL;
FILE *tp_file = NULL;
static int ops = 0;
static time_t t_start;

void init_perf() {
    perf_file = fopen("latency.csv", "w");
    tp_file = fopen("throughput.csv", "w");
    if (perf_file) fprintf(perf_file, "op_id,latency_ms\n");
    if (tp_file) fprintf(tp_file, "sec,ops\n");
}

void log_latency(int op_id, double ms) {
    if (perf_file) { fprintf(perf_file, "%d,%.3f\n", op_id, ms); fflush(perf_file); }
}

void tick_tp() {
    ops++;
    time_t now = time(NULL);
    if (now - t_start >= 1) {
        if (tp_file) { fprintf(tp_file, "%lld,%d\n", (long long)now, ops); fflush(tp_file); }
        ops = 0;
        t_start = now;
    }
}

// ---------- REPLICATION ----------
void replicate(char *key, char *val) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a;
    a.sin_family = AF_INET;
    a.sin_port = htons(REPLICA_PORT);
    a.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (connect(s, (struct sockaddr*)&a, sizeof(a)) != SOCKET_ERROR) {
        char buf[256];
        send(s, "AUTH melike123\n", 15, 0);
        recv(s, buf, sizeof(buf), 0);
        sprintf(buf, "SET %s %s\n", key, val);
        send(s, buf, strlen(buf), 0);
    }
    closesocket(s);
}

// ---------- CLIENT HANDLER ----------
unsigned __stdcall client_handler(void *data) {
    SOCKET c = (SOCKET)data;
    char buf[1024], res[1024];
    int auth = 0;

    while (1) {
        // 1. Clear buffers at the start of each loop
        memset(buf, 0, sizeof(buf));
        memset(res, 0, sizeof(res));

        // 2. Receive data once per iteration
        int r = recv(c, buf, sizeof(buf) - 1, 0);
        if (r <= 0) break;

        buf[r] = 0;
        printf("[MASTER DEBUG] Raw Data Received: |%s|\n", buf);

        // 3. Clean invisible characters (spaces, \n, \r)
        buf[strcspn(buf, "\r\n")] = 0;

        char cmd[20] = {0}, key[50] = {0}, val[100] = {0};
        int parts = sscanf(buf, "%s %s %s", cmd, key, val);

        if (strcmp(cmd, "AUTH") == 0) {
            if (strcmp(key, "melike123") == 0) {
                auth = 1;
                sprintf(res, "AUTH SUCCESS\n");
            } else {
                sprintf(res, "WRONG PASSWORD\n");
            }
        }
        else if (!auth) {
            sprintf(res, "NO AUTH: Please authenticate first!\n");
        }
        else if (strcmp(cmd, "SET") == 0) {
            if (parts < 3) {
                sprintf(res, "ERR: Missing parameters!\n");
            } else {
                int found = 0;
                for (int i = 0; i < count; i++) {
                    if (strcmp(db[i].key, key) == 0) {
                        strcpy(db[i].value, val);
                        found = 1; break;
                    }
                }
                if (!found && count < MAX_ITEMS) {
                    strcpy(db[count].key, key);
                    strcpy(db[count].value, val);
                    count++;
                }
                save_snapshot(); 
                Sleep(1); 
                replicate(key, val); 
                sprintf(res, "OK\n");
                printf("[MASTER] Processed: %s = %s\n", key, val);
            }
        }
        else if (strcmp(cmd, "GET") == 0) {
            int found = 0;
            // Ensure the key is clean before searching
            key[strcspn(key, " ")] = 0; 
            for (int i = 0; i < count; i++) {
                if (strcmp(db[i].key, key) == 0) {
                    sprintf(res, "VALUE: %s\n", db[i].value);
                    found = 1; break;
                }
            }
            if (!found) sprintf(res, "ERR: Not found\n");
        }
        else {
            sprintf(res, "UNKNOWN COMMAND\n");
        }

        send(c, res, (int)strlen(res), 0);
    }
    closesocket(c);
    return 0;
}

int main() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2,2), &wsa);

    init_perf();
    t_start = time(NULL);
    
    // CRITICAL: Load data from file on startup
    load_snapshot();

    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a;
    a.sin_family = AF_INET;
    a.sin_port = htons(PORT);
    a.sin_addr.s_addr = INADDR_ANY;

    bind(s, (struct sockaddr*)&a, sizeof(a));
    listen(s, 5);

    printf("MASTER RUNNING ON PORT 8080...\n");

    while (1) {
        SOCKET c = accept(s, NULL, NULL);
        _beginthreadex(NULL, 0, client_handler, (void*)c, 0, NULL);
    }
}