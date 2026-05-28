#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>             // Bibliotecas (adicionar NVS para não perder moedas)
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_random.h"                    
#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "nvs.h"
#include "esp_http_client.h"

#define UART_NUM UART_NUM_0
#define BUF_SIZE 1024

#define LED_GPIO GPIO_NUM_2
#define BUZZER GPIO_NUM_15

#define WIFI_SSID "Wokwi-GUEST"
#define WIFI_PASS ""

void salvar_moedas();
void carregar_moedas();
void enviar_moedas_online();

int max_num = 100;
int max_tentativas = -1;
int32_t moedas = 0;

int modo_personalizado = 0;

// Itens loja             
int usar_dica = 0;
int usar_dica_avancada = 0;
int usar_paridade = 0;
int usar_radar = 0;
int bonus_tentativas = 0;
int revive = 0;

// Limpar tela no inicio
void print_flush(const char *msg) {
    printf("%s", msg);
    fflush(stdout);
}

void limpar_tela() {
    for (int i = 0; i < 40; i++) printf("\n");
}

// ==========================
int ler_numero(uint8_t *data) {
    while (1) {
        int len = uart_read_bytes(UART_NUM, data, BUF_SIZE - 1, pdMS_TO_TICKS(100));

        if (len > 0) {
            data[len] = '\0';
            strtok((char*)data, "\r\n");

            if (strlen((char*)data) == 0) continue;

            int val = atoi((char*)data);
            printf("%d\n", val);
            return val;
        }
    }
}

// piscar led
void piscar_led(int vezes, int delay_ms) {
    for (int i = 0; i < vezes; i++) {
        gpio_set_level(LED_GPIO, 1);
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
        gpio_set_level(LED_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }
}

void beep(int vezes, int delay_ms) {
    for (int i = 0; i < vezes; i++) {
        gpio_set_level(BUZZER, 1);
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
        gpio_set_level(BUZZER, 0);
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }
}

// abertura jogo
void animacao_abertura() {
    printf("====================================\n");
    printf("        🎮 What a Number? 2.27\n");
    printf("====================================\n");

    piscar_led(2,150);
    beep(1,150);

    print_flush("\nCarregando");
    for (int i = 0; i < 5; i++) {
        print_flush(".");
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    vTaskDelay(pdMS_TO_TICKS(800));
    limpar_tela();
}

// dificuldades
void selecionar_dificuldade() {
    uint8_t data[BUF_SIZE];

    printf("\n==============================\n");
    printf("       ⚙ DIFICULDADE\n");
    printf("==============================\n");
    printf("[1] Fácil   (0-100 | ∞)\n");
    printf("[2] Médio   (0-500 | 10 tentativas)\n");
    printf("[3] Difícil (0-1000 | 15 tentativas)\n");
    printf("[4] Personalizado\n");

    print_flush("\nDigite: ");

    while (1) {
        int op = ler_numero(data);

        if (op == 1) { max_num = 100; max_tentativas = -1; modo_personalizado = 0; break; }
        if (op == 2) { max_num = 500; max_tentativas = 10; modo_personalizado = 0; break; }
        if (op == 3) { max_num = 1000; max_tentativas = 15; modo_personalizado = 0; break; }

        if (op == 4) {
            int temp_max = 0;
            int temp_tentativas = 0;
               //Personalizado
            while (1) {
                print_flush("Escolha o número máximo (1 até 5000): ");
                while (1) {
                    int val = ler_numero(data);
                    if (val >= 1 && val <= 5000) { temp_max = val; break; }
                    print_flush("❌ Valor inválido! Digite entre 1 e 5000: ");
                }

                print_flush("Escolha tentativas (0 = infinito, até 100): ");
                while (1) {
                    int val = ler_numero(data);
                    if (val == 0) { temp_tentativas = -1; break; }
                    if (val > 0 && val <= 100) { temp_tentativas = val; break; }
                    print_flush("❌ Valor inválido! Digite entre 0 e 100: ");
                }

                if (temp_tentativas == -1)
                    printf("Máx: (0 - %d) | Tentativas: ∞\n", temp_max);
                else
                    printf("Máx: (0 - %d) | Tentativas: %d\n", temp_max, temp_tentativas);

                print_flush("[1] Confirmar ✔️ [2] Editar ✏️ ");

                if (ler_numero(data) == 1) {
                    max_num = temp_max;
                    max_tentativas = temp_tentativas;
                    modo_personalizado = 1;
                    break;
                }
            }
            break;
        }
    }
}

// Lojinha do Coqueiro 
void loja() {
    uint8_t data[BUF_SIZE];

    printf("=================================\n");
    printf("     🛒 Lojinha Do Coqueiro\n");
    printf("=================================\n");
    printf("💰 Meyer Coins: %ld MC$\n\n", moedas);

    printf("[1] 💡 Dica ................  80 MC$\n");
    printf("[2] 🔍 Dica Avançada ....... 140 MC$\n");
    printf("[3] ➕ +5 Tentativas ....... 120 MC$\n");
    printf("[4] 🔢 Par/Ímpar ...........  60 MC$\n");
    printf("[5] 📡 Radar ............... 100 MC$\n");
    printf("[6] ❤️ Revive .............. 150 MC$\n");
    printf("[7] 🔙 Voltar ao menu\n");

    print_flush("\nEscolha: ");

    int op = ler_numero(data);   // valores itens

    if (op == 1 && moedas >= 80) { usar_dica = 1; moedas -= 80; salvar_moedas(); printf("\n✅ Comprado! (-80 MC$)\n"); }
    else if (op == 2 && moedas >= 140) { usar_dica_avancada = 1; moedas -= 140; salvar_moedas(); printf("\n✅ Comprado! (-140 MC$)\n"); }
    else if (op == 3 && moedas >= 120) { bonus_tentativas = 5; moedas -= 120; salvar_moedas(); printf("\n✅ Comprado! (-120 MC$)\n"); }
    else if (op == 4 && moedas >= 60) { usar_paridade = 1; moedas -= 60; salvar_moedas(); printf("\n✅ Comprado! (-60 MC$)\n"); }
    else if (op == 5 && moedas >= 100) { usar_radar = 1; moedas -= 100; salvar_moedas(); printf("\n✅ Comprado! (-100 MC$)\n"); }
    else if (op == 6 && moedas >= 150) { revive = 1; moedas -= 150; salvar_moedas(); printf("\n✅ Comprado! (-150 MC$)\n"); }
    else if (op == 7) return;
    else printf("\n❌ MC$ insuficiente ou opção inválida!\n");

    printf("💰 Saldo atual: %ld MC$\n", moedas);
    vTaskDelay(pdMS_TO_TICKS(2000));
}

// moedas += recompensa;
void jogo_task(void *pvParameter) {
    uint8_t data[BUF_SIZE];

    animacao_abertura();
 
    while (1) {           // Menu do Jogo

        printf("====================================\n");
        printf("      🎮 What a Number? 2.16\n");
        printf("====================================\n");
        printf("💰 Meyer Coins: %ld MC$\n\n", moedas);

        printf("[1] Jogar ▶️\n[2] Dificuldade ⚙️\n[3] Loja 🛒\n\nDigite: ");

        int opcao = ler_numero(data);

        if (opcao == 2) { selecionar_dificuldade(); continue; }
        if (opcao == 3) { loja(); continue; }

        int numero = esp_random() % (max_num + 1);
        int tentativas = 0;
        int max_t = max_tentativas + bonus_tentativas;

        int radar = usar_radar;
        int revive_rodada = revive;

        usar_radar = revive = bonus_tentativas = 0;
          // Inicio de partida
        printf("\n🎮 NOVA PARTIDA\n");

        int revive_usado = 0;

        while (1) {

            int chute = ler_numero(data);
            tentativas++;

            printf("\n➡️ Você digitou: %d\n", chute);

            if (max_t == -1)
                printf("Tentativas: %d | ∞\n", tentativas);
            else
                printf("Tentativas: %d | Restantes: %d\n", tentativas, max_t - tentativas);

            if (chute == numero) {

                int recompensa = 0;

                if (!modo_personalizado) {

                    if (max_num == 100) recompensa = 8;
                    else if (max_num == 500) recompensa = 15;
                    else if (max_num == 1000) recompensa = 30;

                    if (tentativas == 1) recompensa += 20;
                    else if (tentativas <= 3) recompensa += 10;
                    else if (tentativas <= 5) recompensa += 5;
                    else if (tentativas <= 10) recompensa += 3;

                    if (max_num == 500) recompensa += 5;
                    if (max_num == 1000) recompensa += 10;
                }

                moedas += recompensa;
                salvar_moedas();
                enviar_moedas_online();

                printf("\n🎉 ACERTOU!\n");
                printf("Número: %d\n", numero);
                printf("💰 +%d MC$\n", recompensa);
                printf("🏦 Total: %ld MC$\n", moedas);

                piscar_led(10,120);
                beep(3,100);
                break;
            }

            int diff = abs(chute - numero);

            if (radar) {
                if (diff > max_num/2) printf("📡 MUITO LONGE\n");
                else if (diff > max_num/4) printf("📡 LONGE\n");
                else printf("📡 PERTO\n");
            }

            if (chute < numero) {
                if (diff <= 10)
                    printf("🔥 PERTO! Mas é MAIOR\n");
                else
                    printf("⬆️ O número é MAIOR\n");
            } else {
                if (diff <= 10)
                    printf("🔥 PERTO! Mas é MENOR\n");
                else
                    printf("⬇️ O número é MENOR\n");
            }

            if (max_t != -1 && tentativas >= max_t) {
                if (revive_rodada && !revive_usado) {
                    printf("\n❤️ REVIVE! Última chance!\n");
                    revive_usado = 1;
                    max_t++;
                } else {
                    printf("\n💀 GAME OVER\n");
                    printf("Número era: %d\n", numero);
                    printf("💰 Saldo: %ld MC$\n", moedas);
                    break;
                }
            }
        }
    }
}

// NVS - Salvar moedas
void salvar_moedas() {

    nvs_handle_t meu_nvs;

    esp_err_t err = nvs_open("dados", NVS_READWRITE, &meu_nvs);

    if (err == ESP_OK) {

        nvs_set_i32(meu_nvs, "moedas", moedas);
        nvs_commit(meu_nvs);
        nvs_close(meu_nvs);
    }
}

// NVS - Carregar moedas
void carregar_moedas() {

    nvs_handle_t meu_nvs;

    esp_err_t err = nvs_open("dados", NVS_READWRITE, &meu_nvs);

    if (err == ESP_OK) {

        nvs_get_i32(meu_nvs, "moedas", &moedas);
        nvs_close(meu_nvs);
    }
}

void wifi_init() {

    esp_netif_init();
    esp_event_loop_create_default();

    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS
        },
    };

    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);

    esp_wifi_start();

    printf("\n📶 Conectando ao Wi-Fi...\n");

    esp_wifi_connect();

    vTaskDelay(pdMS_TO_TICKS(5000));

    printf("✅ Wi-Fi conectado!\n");

     vTaskDelay(pdMS_TO_TICKS(2000));
}

void enviar_moedas_online() {

    char json[128];

    sprintf(json, "{\"data\":{\"coins\":%ld}}", moedas);

    esp_http_client_config_t config = {
        .url = "http://triggers.app.wnology.io/webhooks/h11rc7GrKieJFd-oYRjqb1DBfd5Lv_O2rPkjOy44",
        .method = HTTP_METHOD_POST,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);

    esp_http_client_set_header(client, "Content-Type", "application/json");

    esp_http_client_set_post_field(client, json, strlen(json));

    printf("\n☁️ Enviando dados para Wegnology...\n");

    esp_err_t err = esp_http_client_perform(client);

    if (err == ESP_OK) {
        printf("✅ Dados enviados!\n");
    } else {
        printf("❌ Erro ao enviar dados.\n");
    }

    esp_http_client_cleanup(client);
}                                                                  //nvs_get_i32()

void app_main(void) {

    nvs_flash_init();
    carregar_moedas();

    wifi_init();

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << LED_GPIO) | (1ULL << BUZZER),
        .mode = GPIO_MODE_OUTPUT
    };
    gpio_config(&io_conf);

    uart_config_t uart_config = {
        .baud_rate = 115200
    };

    uart_param_config(UART_NUM, &uart_config);
    uart_driver_install(UART_NUM, BUF_SIZE * 2, 0, 0, NULL, 0);

    xTaskCreate(jogo_task, "jogo_task", 4096, NULL, 1, NULL);
}