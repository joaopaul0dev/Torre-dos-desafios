# Torre dos Desafios

Projeto educativo apresentado em X Congresso sobre Tecnologias na Educação (Ctrl+E 2026). A torre usa um sensor ultrassônico para estimar quantos blocos foram empilhados e mostra na interface web a imagem do número correspondente em Libras.

## Como funciona

1. O ESP32 mede a distância entre o sensor e o topo da torre.
2. A distância é convertida em uma quantidade estimada de blocos, limitada ao intervalo de 0 a 10.
3. Uma leitura só é confirmada depois de permanecer estável por 1,5 segundo.
4. O ESP32 disponibiliza a contagem por HTTP e a página consulta esse valor a cada segundo.
5. Quando a contagem muda, a interface exibe uma animação e carrega a imagem do número em Libras hospedada no computador configurado.

## Hardware

- ESP32
- Sensor ultrassônico HC-SR04 ou equivalente
- Torre de blocos com altura aproximada e regular
- Computador na mesma rede Wi-Fi para hospedar as imagens dos números

| Componente | ESP32 |
| --- | --- |
| TRIG do sensor | GPIO 18 |
| ECHO do sensor | GPIO 4 |
| GND do sensor | GND |
| VCC do sensor | Conforme a especificação do sensor |

**Atenção:** o pino ECHO de muitos módulos HC-SR04 fornece sinal de 5 V, enquanto o ESP32 aceita no máximo 3,3 V em suas GPIOs. Use um divisor de tensão ou conversor de nível lógico antes de conectar ECHO ao ESP32.

## Preparação

1. Abra `Torre-dos-desafios.ino` no Arduino IDE e selecione uma placa ESP32 compatível.
2. Instale o suporte de placas ESP32 pelo gerenciador de placas do Arduino IDE, se ainda não estiver instalado. `WiFi.h` e `WebServer.h` são bibliotecas do core ESP32.
3. Copie `config.example.h` para `config.h` na mesma pasta do sketch.
4. Preencha `WIFI_SSID`, `WIFI_PASSWORD` e `IMAGE_SERVER_IP` em `config.h`. Esse arquivo é ignorado pelo Git para evitar a publicação das credenciais.
5. Hospede no computador configurado os arquivos `zero.png`, `um.png`, `dois.png`, `tres.png`, `quatro.png`, `cinco.png`, `seis.png`, `sete.png`, `oito.png`, `nove.png` e `dez.png`, acessíveis pela raiz do servidor HTTP.
6. Grave o firmware no ESP32. Abra o Monitor Serial em **115200 baud** e acesse no navegador o endereço IP exibido pelo dispositivo.

O ESP32 e o navegador precisam estar conectados à mesma rede. O computador das imagens também precisa ser alcançável por essa rede; permita conexões HTTP de entrada no firewall, se necessário. Reserve um IP para esse computador no roteador ou atualize `IMAGE_SERVER_IP` caso ele mude.

## Ajustes da medição

Os pinos e parâmetros principais ficam no início de `Torre-dos-desafios.ino`:

- `EMPTY_TOWER_HEIGHT_CM`: distância medida com a torre vazia (20 cm por padrão).
- `BLOCK_HEIGHT_CM`: altura aproximada de cada bloco (2 cm por padrão).
- `MAX_BLOCKS`: limite exibido (10).
- `STABILIZATION_TIME_MS`: tempo para confirmar uma leitura (1500 ms).

Meça a distância real da montagem vazia e a altura média dos blocos para calibrar a contagem. A geometria e a posição do sensor afetam a precisão.

## Interface e rotas HTTP

- `GET /` serve a interface web.
- `GET /dados` responde com a quantidade confirmada em texto simples, de 0 a 10.

As imagens numeradas são servidas pelo computador definido em `IMAGE_SERVER_IP`. A animação de boas-vindas e a animação de transição são carregadas de URLs externas; elas exigem conexão à internet. As imagens dos números continuam dependentes do servidor local configurado.

## Limitações

- A contagem é estimada pela distância e pela altura configurada dos blocos; objetos irregulares ou deslocados podem afetar a leitura.
- A interface mostra os números de 0 a 10 em Libras por meio de imagens estáticas. Ela não reconhece gestos nem traduz frases ou sinais arbitrários.
- O firmware espera a conexão Wi-Fi durante a inicialização.
