#include <WiFi.h>
#include <WebServer.h>

#include "config.h"

namespace {

constexpr uint8_t TRIG_PIN = 18;
constexpr uint8_t ECHO_PIN = 4;
constexpr uint16_t WEB_SERVER_PORT = 80;
constexpr int EMPTY_TOWER_HEIGHT_CM = 20;
constexpr int BLOCK_HEIGHT_CM = 2;
constexpr int MAX_BLOCKS = 10;
constexpr unsigned long SENSOR_TIMEOUT_US = 30000;
constexpr unsigned long STABILIZATION_TIME_MS = 1500;
constexpr unsigned long SERIAL_STATUS_INTERVAL_MS = 3000;

WebServer server(WEB_SERVER_PORT);

int confirmedBlockCount = 0;
int provisionalBlockCount = 0;
unsigned long lastProvisionalChangeMs = 0;
unsigned long lastSerialStatusMs = 0;

const char PAGE_HTML[] PROGMEM = R"=====(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Torre dos Desafios</title>
    <style>
        :root { --primary: #38bdf8; --bg: #0f172a; --card: #1e293b; }
        body { background: var(--bg); margin: 0; display: flex; justify-content: center; align-items: center; min-height: 100vh; overflow: hidden; }
        #boasVindas {
            position: fixed;
            inset: 0;
            background: var(--bg);
            display: flex;
            justify-content: center;
            align-items: center;
            z-index: 9999;
            transition: opacity 1.2s ease-in-out;
        }
        #boasVindas img {
            width: 500px;
            max-width: 90%;
            border-radius: 30px;
            box-shadow: 0 0 50px rgba(56, 189, 248, 0.3);
        }
        .card { background: var(--card); padding: 20px; border-radius: 30px; width: 90%; max-width: 500px; box-shadow: 0 15px 35px rgba(0,0,0,0.5); border: 1px solid #334155; }
        #imagemArea { width: 100%; height: min(450px, 70vh); display: flex; justify-content: center; align-items: center; background: #000; border-radius: 20px; overflow: hidden; position: relative; }
        #imagemPrincipal { width: 100%; height: 100%; object-fit: contain; }
        .progress-container { width: 100%; background: rgba(0,0,0,0.5); height: 12px; position: absolute; bottom: 0; left: 0; display: none; }
        .progress-bar { width: 0%; height: 100%; background: var(--primary); transition: width 7s linear; }
    </style>
</head>
<body>
    <div id="boasVindas">
        <img alt="" src="https://www.image2url.com/r2/default/gifs/1778612673738-ff2c57ba-1fc0-48f6-a85a-27608604c61d.gif">
    </div>

    <main class="card">
        <div id="imagemArea">
            <img id="imagemPrincipal" alt="Número zero em Libras" src="http://IMAGE_SERVER_IP/zero.png">
            <div class="progress-container" id="pCont" aria-hidden="true">
                <div class="progress-bar" id="pBar"></div>
            </div>
        </div>
    </main>

    <script>
        const imageServerIp = 'IMAGE_SERVER_IP';
        const numberImages = {
            0: 'zero.png', 1: 'um.png', 2: 'dois.png', 3: 'tres.png',
            4: 'quatro.png', 5: 'cinco.png', 6: 'seis.png', 7: 'sete.png',
            8: 'oito.png', 9: 'nove.png', 10: 'dez.png'
        };
        const brickAnimationUrl = 'https://www.image2url.com/r2/default/gifs/1778607738665-bd4bfd3d-6a83-4b1f-8745-e2872d60a9af.gif';
        let lastBlockCount = -1;
        let isAnimating = false;

        setTimeout(() => {
            const welcome = document.getElementById('boasVindas');
            welcome.style.opacity = '0';
            setTimeout(() => welcome.style.display = 'none', 1200);
        }, 4000);

        function showBlockCount(count) {
            isAnimating = true;
            const image = document.getElementById('imagemPrincipal');
            const progressBar = document.getElementById('pBar');
            const progressContainer = document.getElementById('pCont');

            progressContainer.style.display = 'block';
            progressBar.style.transition = 'none';
            progressBar.style.width = '0%';
            setTimeout(() => {
                progressBar.style.transition = 'width 7s linear';
                progressBar.style.width = '100%';
                image.src = brickAnimationUrl + '?t=' + Date.now();
            }, 100);
            setTimeout(() => {
                image.src = 'http://' + imageServerIp + '/' + (numberImages[count] || numberImages[0]);
                image.alt = 'Número ' + count + ' em Libras';
                progressContainer.style.display = 'none';
                isAnimating = false;
            }, 7000);
        }

        async function checkBlockCount() {
            if (isAnimating) return;

            try {
                const response = await fetch('/dados', { cache: 'no-store' });
                if (!response.ok) throw new Error('HTTP ' + response.status);

                const count = Number.parseInt(await response.text(), 10);
                if (!Number.isInteger(count) || count === lastBlockCount) return;
                if (lastBlockCount === -1) {
                    lastBlockCount = count;
                    return;
                }

                lastBlockCount = count;
                showBlockCount(count);
            } catch (error) {
                console.error('Não foi possível consultar a contagem:', error);
            }
        }

        setInterval(checkBlockCount, 1000);
    </script>
</body>
</html>
)=====";

int readDistanceCm() {
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG_PIN, LOW);

    const unsigned long durationUs = pulseIn(ECHO_PIN, HIGH, SENSOR_TIMEOUT_US);
    if (durationUs == 0) {
        return EMPTY_TOWER_HEIGHT_CM;
    }

    return static_cast<int>((durationUs * 0.034f) / 2.0f);
}

int countBlocksFromDistance(int distanceCm) {
    int count = (EMPTY_TOWER_HEIGHT_CM - distanceCm + (BLOCK_HEIGHT_CM / 2))
        / BLOCK_HEIGHT_CM;
    if (count < 0) count = 0;
    if (count > MAX_BLOCKS) count = MAX_BLOCKS;
    return count;
}

void updateConfirmedCount(int currentReading) {
    if (currentReading != provisionalBlockCount) {
        provisionalBlockCount = currentReading;
        lastProvisionalChangeMs = millis();

        Serial.print("[SENSOR] Leitura provisoria: ");
        Serial.print(provisionalBlockCount);
        Serial.println(" bloco(s). Aguardando estabilizacao...");
        return;
    }

    if (millis() - lastProvisionalChangeMs <= STABILIZATION_TIME_MS
        || confirmedBlockCount == provisionalBlockCount) {
        return;
    }

    confirmedBlockCount = provisionalBlockCount;
    Serial.println("=========================================");
    Serial.print("[CONTAGEM CONFIRMADA]: ");
    Serial.print(confirmedBlockCount);
    Serial.println(" bloco(s) na torre!");
    Serial.println("=========================================");
}

void logSensorStatus(int distanceCm, int currentReading) {
    if (millis() - lastSerialStatusMs <= SERIAL_STATUS_INTERVAL_MS) return;

    lastSerialStatusMs = millis();
    Serial.print("[INFO] Distancia: ");
    Serial.print(distanceCm);
    Serial.print(" cm | Leitura: ");
    Serial.print(currentReading);
    Serial.print(" | Contagem confirmada: ");
    Serial.println(confirmedBlockCount);
}

void connectToWifi() {
    Serial.print("Conectando ao Wi-Fi: ");
    Serial.println(WIFI_SSID);

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print('.');
    }

    Serial.println("\n[Wi-Fi] Conectado!");
    Serial.print("[Wi-Fi] IP do ESP32: ");
    Serial.println(WiFi.localIP());
    Serial.print("[Wi-Fi] Servidor das imagens: ");
    Serial.println(IMAGE_SERVER_IP);
    Serial.print("[WEB] Abra http://");
    Serial.println(WiFi.localIP());
}

void configureWebServer() {
    server.on("/", HTTP_GET, []() {
        String page = FPSTR(PAGE_HTML);
        page.replace("IMAGE_SERVER_IP", IMAGE_SERVER_IP);
        server.send(200, "text/html; charset=utf-8", page);
    });

    server.on("/dados", HTTP_GET, []() {
        server.send(200, "text/plain; charset=utf-8", String(confirmedBlockCount));
    });

    server.onNotFound([]() {
        server.send(404, "text/plain; charset=utf-8", "Rota nao encontrada");
    });

    server.begin();
    Serial.println("[WEB] Servidor iniciado na porta 80");
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n--- INICIALIZANDO TORRE DOS DESAFIOS ---");

    pinMode(TRIG_PIN, OUTPUT);
    pinMode(ECHO_PIN, INPUT);

    connectToWifi();
    configureWebServer();
}

void loop() {
    server.handleClient();

    const int distanceCm = readDistanceCm();
    const int currentReading = countBlocksFromDistance(distanceCm);

    updateConfirmedCount(currentReading);
    logSensorStatus(distanceCm, currentReading);

    delay(100);
}
