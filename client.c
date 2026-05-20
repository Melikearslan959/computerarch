#include <stdio.h>
#include <string.h>
#include <winsock2.h>
#include <time.h>

#pragma comment(lib, "ws2_32.lib")

#define MASTER_PORT 8080
#define REPLICA_PORT 8081
#define IP "127.0.0.1"

SOCKET current_sock = INVALID_SOCKET;

// Bağlantı fonksiyonu
SOCKET connect_node(int port) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID_SOCKET) return INVALID_SOCKET;

    struct sockaddr_in a;
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    a.sin_addr.s_addr = inet_addr(IP);

    if (connect(s, (struct sockaddr*)&a, sizeof(a)) == SOCKET_ERROR) {
        closesocket(s);
        return INVALID_SOCKET;
    }
    return s;
}

// Bağlantı koptuğunda Replica'ya geçiş (Failover)
SOCKET reconnect() {
    printf("\n[FAILOVER] Connection lost, switching to Replica...\n");
    Sleep(500); 

    SOCKET s = connect_node(REPLICA_PORT);
    if (s != INVALID_SOCKET) {
        char tmp[100] = {0};
        send(s, "AUTH melike123\n", 15, 0); // Şifreyi Master ile uyumlu yaptık
        recv(s, tmp, sizeof(tmp)-1, 0); 
        printf("[FAILOVER] Connected to Replica successfully.\n");
    } else {
        printf("[FAILOVER] Replica is also unreachable!\n");
    }
    return s;
}

// --- YENİ: OTOMATİK CSV YAZAN STRESS TEST FONKSİYONU ---
void run_stress_test(SOCKET s, int count) {
    printf("[STRESS] Starting stress test with %d operations...\n", count);
    
    // Verileri otomatik yazdıracağımız dosyayı oluştur/aç
    FILE *fp = fopen("grafik_data.csv", "w");
    if (fp == NULL) {
        printf("[ERROR] Could not create CSV file!\n");
        return;
    }
    // Başlık satırını dosyaya yaz
    fprintf(fp, "sec,ops\n"); 

    clock_t start_total = clock();
    int success_count = 0;
    
    // Saniye takibi için değişkenler
    int ops_in_current_sec = 0;
    int current_sec = 1;

    for (int i = 0; i < count; i++) {
        char cmd[256];
        char res[1024] = {0};
        sprintf(cmd, "SET key_%d value_%d\n", i, i);
        
        if (send(s, cmd, (int)strlen(cmd), 0) <= 0) break;
        if (recv(s, res, sizeof(res) - 1, 0) <= 0) break;

        success_count++;
        ops_in_current_sec++; // Bu saniyedeki işlemi say

        // Zaman kontrolü: 1 saniye doldu mu?
        clock_t now = clock();
        double elapsed = (double)(now - start_total) / CLOCKS_PER_SEC;
        
        if (elapsed >= current_sec) {
            // 1 saniye dolduysa dosyaya yaz ve sayacı sıfırla
            fprintf(fp, "%d,%d\n", current_sec, ops_in_current_sec);
            printf("[STRESS LOG] Sec: %d -> Ops: %d\n", current_sec, ops_in_current_sec); // Ekranda da gör
            
            ops_in_current_sec = 0; // Yeni saniye için sıfırla
            current_sec++;
        }
    }

    // Döngü bittiğinde, son saniyenin artakalan işlemlerini de dosyaya yaz
    if (ops_in_current_sec > 0) {
        fprintf(fp, "%d,%d\n", current_sec, ops_in_current_sec);
    }
    
    fclose(fp); // Dosyayı kaydet ve kapat

    clock_t end_total = clock();
    double total_time = (double)(end_total - start_total) / CLOCKS_PER_SEC;
    
    printf("\n--- STRESS TEST RESULT ---\n");
    printf("Total Ops: %d\n", success_count);
    printf("Total Time: %.2f seconds\n", total_time);
    if (success_count > 0) {
        printf("Avg Latency: %.2f ms\n", (total_time * 1000) / success_count);
    }
    printf("--------------------------\n");
    printf(">>> Veriler 'grafik_data.csv' dosyasina basariyla kaydedildi! <<<\n");
    printf("--------------------------\n");
}

int main() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2,2), &wsa);

    current_sock = connect_node(MASTER_PORT);
    if (current_sock != INVALID_SOCKET) {
        printf("[CLIENT] Connected to Master (Port: %d)\n", MASTER_PORT);
    } else {
        printf("[CLIENT] Master unreachable, trying Replica...\n");
        current_sock = connect_node(REPLICA_PORT);
    }

    if (current_sock == INVALID_SOCKET) {
        printf("[FATAL] No server available.\n");
        return 1;
    }

    char reply[1024], msg[1024];

    // İlk Giriş (Auth)
    printf("Logging in...\n");
    send(current_sock, "AUTH melike123\n", 15, 0);
    memset(reply, 0, sizeof(reply));
    recv(current_sock, reply, sizeof(reply)-1, 0);
    printf("Server: %s", reply);

    while (1) {
        printf("> ");
        if (!fgets(msg, sizeof(msg), stdin)) break;
        msg[strcspn(msg, "\r\n")] = 0;
        if (strlen(msg) == 0) continue; 

        // --- STRESS KOMUTU KONTROLÜ ---
        if (strncmp(msg, "STRESS", 6) == 0) {
            int num = 0;
            sscanf(msg, "STRESS %d", &num);
            if (num <= 0) num = 10; // Varsayılan 10 işlem
            run_stress_test(current_sock, num);
            continue; // Normal komut döngüsüne girme, başa dön
        }

        char sendbuf[1024];
        int len = sprintf(sendbuf, "%s\n", msg);

        if (send(current_sock, sendbuf, len, 0) <= 0) {
            current_sock = reconnect();
            if (current_sock == INVALID_SOCKET) break;
            continue;
        }

        memset(reply, 0, sizeof(reply)); 
        int r = recv(current_sock, reply, sizeof(reply)-1, 0);
        if (r <= 0) {
            current_sock = reconnect();
            if (current_sock == INVALID_SOCKET) break;
            continue;
        }
        printf("%s", reply);
    }

    closesocket(current_sock);
    WSACleanup();
    return 0;
}