# Sistema de Controle de Acesso IoT (ESP8266 + ESP32-CAM + Firebase)

Protótipo funcional de fechadura inteligente de baixo custo com autenticação por **biometria e senha**, auditoria visual automática em **cartão MicroSD** e registro de logs em tempo real no **Firebase Realtime Database**.

Desenvolvido como Trabalho de Conclusão de Curso (**TCC — Nota 10,0**) em Ciência da Computação na FAM — Centro Universitário das Américas.

## Protótipo Físico

| Vista Frontal (Teclado, Biometria e ESP32-CAM) | Vista Traseira (ESP8266 Mestre/Biometria e Servo) |
| :---: | :---: |
| ![Vista frontal do protótipo](./docs/images/prototipo-frente.jpg) | ![Vista traseira do protótipo](./docs/images/prototipo-costas.jpg) |

## Arquitetura do Sistema

O sistema utiliza **3 microcontroladores distribuídos** na rede local com IPs estáticos se comunicando via requisições HTTP internas, mantendo a operação crítica local independente da nuvem e sincronizando eventos de auditoria com o Firebase:

```mermaid
flowchart LR
    BIO["ESP 2 (ESP8266)<br/>Biometria AS608<br/>192.168.137.202"] <-->|"HTTP (/abrir_bio, /falha_bio,<br/>/cadastrar, /excluir)"| GW["ESP 1 (ESP8266 — Mestre)<br/>Teclado 4x4 + Servo + EEPROM<br/>192.168.137.201"]
    GW -->|"HTTP (/tirar_foto?tipo=...)"| CAM["ESP 3 (ESP32-CAM)<br/>Captura VGA + MicroSD + Galeria Web<br/>192.168.137.200"]
    GW -->|"HTTPS (Logs em tempo real)"| FB[("Firebase Realtime Database")]
```

### Módulos

- **`esp1-gateway-teclado/` (ESP8266 — Nó Mestre):**
  - Lê o teclado matricial 4×4 e aciona o servo motor da fechadura com trancamento automático após 3 segundos.
  - Armazena e permite alterar a senha mestra na **EEPROM** do microcontrolador.
  - Recebe eventos da biometria (`/abrir_bio`, `/falha_bio`), dispara capturas na câmera (`/tirar_foto`) e envia comandos de gestão biométrica.
  - Grava logs de `aberturas`, `falhas` e `gerenciamento` com *server timestamp* no Firebase Realtime Database.
- **`esp2-biometria/` (ESP8266 + AS608):**
  - Leitura contínua não-bloqueante de impressões digitais com *cooldown* entre tentativas.
  - Expõe endpoints HTTP internos (`/cadastrar?id=`, `/excluir?id=`, `/apagar_tudo`) controlados pelo nó mestre para gestão de até 127 digitais.
- **`esp3-camera-sd/` (ESP32-CAM OV2640 + MicroSD):**
  - Captura snapshots JPEG (VGA 640×480) em eventos de abertura ou falha (`ABERTURA`, `FALHA_BIO`, `FALHA_SENHA`).
  - Nomeia os arquivos com data e hora sincronizadas via **NTP** (`pool.ntp.org`) e salva no cartão SD (`SD_MMC`).
  - Serve uma galeria web simples na porta 80 para consulta e download das imagens salvas.

## Hardware Utilizado

- 2× ESP8266 NodeMCU (Gateway/Teclado e Módulo Biométrico)
- 1× ESP32-CAM (OV2640) + Cartão MicroSD
- 1× Sensor Biométrico Óptico AS608
- 1× Teclado Matricial de Membrana 4×4
- 1× Micro Servo Motor (SG90)
- Protoboard, jumpers e estrutura em MDF simulando porta/fechadura

## Comandos pelo Teclado (Nó Mestre)

| Sequência | Ação |
| :--- | :--- |
| `<senha>#` | Libera a fechadura, registra log e aciona foto (`ABERTURA`) |
| `*` | Limpa a digitação atual |
| `<senha>D<nova_senha>#` | Altera e grava a nova senha na EEPROM |
| `<senha>00<id>#` | Inicia cadastro biométrico no ID informado (`1` a `127`) |
| `<senha>0<id>#` | Remove a digital cadastrada no ID informado |
| `<senha>C#` | Limpa o banco de digitais do sensor biométrico |

## Como Configurar e Compilar

1. Em cada pasta (`esp1-gateway-teclado`, `esp2-biometria` e `esp3-camera-sd`), copie `secrets.example.h` para `secrets.h` e preencha suas credenciais de Wi-Fi e Firebase (`secrets.h` está no `.gitignore`).
2. Instale na **Arduino IDE** os pacotes das placas **ESP8266** e **ESP32** e as bibliotecas:
   - `Keypad`
   - `Firebase ESP Client` (Mobizt)
   - `Adafruit Fingerprint Sensor Library`
3. Ajuste os IPs estáticos conforme a sub-rede local e faça o upload de cada `.ino` em seu respectivo módulo.

## Equipe & Autoria (TCC — FAM)

- **Renner Cassiano da Silva Santos** — Desenvolvimento do firmware C++, integração HTTP/Firebase entre os 3 microcontroladores e montagem do protótipo físico
- Aryadne Gomes Silverio
- Edson Gabriel Silva
- Felipe Durino Patriota
- João Paulo Silva Sousa
- Victor Fernandes Pires

**Orientador:** Prof. Me. Ranieri Marinho de Souza
