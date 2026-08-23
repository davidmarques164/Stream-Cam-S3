# ESP32-S3-CAM — Stream + Coleta de Dataset (Edge Impulse)

Projeto PlatformIO para o **ESP32-S3-WROOM-1 (N16R8)** com câmera via
conector FPC. Serve um stream de vídeo MJPEG pela rede local e uma rota
de foto única, usada para montar um dataset de parafusos em esteira
para treinar um modelo de detecção de objetos (contagem) no Edge Impulse.

## Hardware

- Placa: ESP32-S3-WROOM-1 N16R8 (16 MB Flash, 8 MB PSRAM) — 2x USB-C
- Câmera: conector FPC (pinagem equivalente ao `CAMERA_MODEL_ESP32S3_EYE`)
- **PSRAM é obrigatória** para a câmera funcionar em resolução alta

## Estrutura do projeto

```
esp32s3-cam-stream/
├── platformio.ini          # config da board, flags de build, libs
├── include/ (ou src/)
│   └── camera_pins.h        # pinagem da câmera
├── src/
│   └── main.cpp              # firmware principal
└── capturar_dataset.py       # script para coletar fotos do dataset
```

## Firmware (`main.cpp`)

- **WiFiManager**: na primeira vez (ou se não houver rede salva), a placa
  cria um Access Point chamado `ESP32-S3-CAM`. Conecte nele pra escolher
  sua rede WiFi doméstica pelo portal de configuração
  (abre sozinho, ou acesse `192.168.4.1`). Nas próximas vezes, conecta
  direto na rede salva.
- Resolução da câmera: **UXGA (1600x1200)**, boa para objetos pequenos
  como parafusos.
- Duas rotas HTTP:
  | Rota | O que faz |
  |---|---|
  | `http://IP_DA_PLACA/` (ou qualquer rota) | Stream MJPEG contínuo (vídeo ao vivo) |
  | `http://IP_DA_PLACA/capture` | Retorna **uma foto única** em JPEG (usado pelo script de dataset) |

O IP da placa aparece no **Monitor Serial** (115200 baud) após conectar.

## Como gravar

```bash
pio run --target upload
pio device monitor
```

Se `pio` não for reconhecido no terminal, use os botões da extensão
PlatformIO (ícone da formiga) na barra lateral do VS Code, ou abra um
terminal via `Ctrl+Shift+P → PlatformIO: New Terminal`.

## Coletando o dataset (`capturar_dataset.py`)

```bash
pip install requests
python capturar_dataset.py
```

Antes de rodar, edite no topo do arquivo:
```python
ESP32_IP = "192.168.1.50"   # IP do monitor serial
MODO = "manual"              # "manual" (Enter a cada foto) ou "timer"
```

- **Modo manual** (padrão, recomendado): você arruma os parafusos na
  esteira parada e aperta **Enter** a cada foto — evita borrão de
  movimento e dá controle sobre a variedade do dataset.
- **Modo timer**: tira uma foto a cada `INTERVALO_TIMER` segundos,
  automaticamente, sem intervenção.

As fotos são salvas em `dataset_parafusos/`, nomeadas
`parafuso_001_<timestamp>.jpg`, `parafuso_002_...` etc.

> O script **não** envia as fotos para o Edge Impulse automaticamente —
> isso é um passo manual separado (ver abaixo).

## Enviando para o Edge Impulse

**Opção 1 — pela interface do Studio**
Data acquisition → Upload data → arraste a pasta `dataset_parafusos/`.

**Opção 2 — via CLI**
```bash
npm install -g edge-impulse-cli
edge-impulse-uploader --category split dataset_parafusos/*.jpg
```
(`--category split` divide automaticamente ~80/20 entre treino e teste)

## Fluxo recomendado no Edge Impulse Studio

1. **Labeling queue**: desenhe bounding boxes em cada parafuso, rotulando
   como `screw` (classe única, para contar todos independente do tipo).
2. **Impulse design** → Image → **Object Detection** → modelo
   **FOMO (MobileNetV2)** — leve o suficiente para rodar no ESP32-S3.
3. Treine, avalie, e gere a biblioteca Arduino/PlatformIO pronta para
   embarcar de volta neste mesmo projeto.

## Notas / troubleshooting

- **Brownout / reset em loop**: fonte de energia fraca. Use cabo USB de
  boa qualidade e, se possível, fonte de parede em vez da porta do PC.
- **Duas portas USB-C**: uma é a serial de programação (a que o
  PlatformIO usa para upload/monitor), a outra é USB nativo do chip.
  Se o upload falhar em uma, tente a outra.
- **Stream/foto só acessível na mesma rede WiFi** — para acesso remoto
  seria necessário VPN (ex: Tailscale) ou tunelamento (ex: ngrok),
  não implementado neste projeto por padrão (sem autenticação no código).
- **Esqueceu a senha WiFi salva?** Descomente `wm.resetSettings();` no
  `setup()`, grave uma vez, depois comente de novo.
