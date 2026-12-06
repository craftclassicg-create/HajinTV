# HajinTV

Leitor de listas **M3U / IPTV** em C++ para **Nintendo Switch** (homebrew `.nro`), com tema escuro inspirado no **SaimoTV**, reprodução nativa de vídeo e áudio com **FFmpeg + SDL2**, pesquisa com o teclado nativo do Switch e compilação automática via **GitHub Actions** (`devkitpro/devkita64`).

## Funcionalidades

- **Tema escuro inspirado no SaimoTV** em resolução lógica `1280x720` (com fonte do sistema via `pl` + `SDL2_ttf`).
- **Listas M3U diretas (sem utilizador nem palavra-passe)**:
  - Por **link HTTP/HTTPS** adicionado diretamente na Switch (via teclado nativo) ou através do ficheiro `sdmc:/switch/HajinTV/lists.txt`.
  - Por **ficheiro local** `.m3u` / `.m3u8` colocado em `sdmc:/switch/HajinTV/` ou `sdmc:/switch/HajinTV/lists/`.
- **Suporte completo a `User-Agent` e `Referer`**:
  - Diretivas `#EXTVLCOPT:http-user-agent=...` e `#EXTVLCOPT:http-referrer=...` / `#EXTVLCOPT:http-referer=...`.
  - Atributos `#EXTINF` (`user-agent="..."`, `referer="..."`, `referrer="..."`).
  - Cabeçalhos `#KODIPROP:inputstream.adaptive.stream_headers=...`.
  - Sufixos no URL estilo Kodi/IPTV (`http://exemplo.com/live.m3u8|User-Agent=...&Referer=...`).
  - Configuração global e por lista na aba **Listas** (`sdmc:/switch/HajinTV/config.ini` e `playlists.tsv`).
- **5 Abas organizadas**:
  - **Ao Vivo** — canais em direto com filtro por grupos.
  - **Filmes** — conteúdos VOD classificados automaticamente.
  - **Séries** — episódios e séries classificados automaticamente (padrões `S01E01`, `1x01`, grupos de séries, novelas, animes, etc.).
  - **Favoritos** — favoritos persistidos em `sdmc:/switch/HajinTV/favorites.txt`.
  - **Listas** — gestão de links remotos, ficheiros locais no cartão SD e cabeçalhos `User-Agent` / `Referer`.
- **Pesquisa com o teclado nativo do Nintendo Switch** (`swkbdShow`), insensível a maiúsculas e acentos em português.
- **Reprodutor FFmpeg + SDL2**:
  - Descodificação multithread de vídeo (`YUV420P` direto via `SDL_UpdateYUVTexture`) e reamostragem de áudio com `libswresample` (`48 kHz` estéreo via `SDL_QueueAudio`).
  - Sincronização A/V, suporte a transmissões em direto, VOD com avanço/recuo, rádios/áudio, controlo de volume, mute e proporção de ecrã (`Ajustar`, `Preencher`, `16:9`).

## Estrutura do projeto

```text
HajinTV/
├── .github/
│   └── workflows/
│       └── build.yml      # Compilação automática com devkitpro/devkita64 e artifact HajinTV.nro
├── source/
│   ├── m3u.hpp            # Parser M3U, libcurl, User-Agent/Referer, classificação e persistência no SD
│   ├── player.hpp         # Reprodutor de vídeo e áudio com FFmpeg + SDL2
│   └── main.cpp           # Interface SaimoTV (tema escuro), abas, teclado nativo e loop principal
├── Makefile               # Build libnx + switch-pkg-config (SDL2, SDL2_ttf, libcurl, FFmpeg)
└── README.md
```

## Pasta no cartão SD

Copie o `HajinTV.nro` para `sdmc:/switch/HajinTV/HajinTV.nro`.

- **Ficheiros locais**: coloque ficheiros `.m3u` ou `.m3u8` em `sdmc:/switch/HajinTV/` ou `sdmc:/switch/HajinTV/lists/`.
- **Links pré-configurados (opcional)**: pode criar `sdmc:/switch/HajinTV/lists.txt` com um link por linha (ou `Nome da Lista|https://...`).

## Controlos

### Navegação
| Botão | Ação |
| --- | --- |
| `L` / `R` | Mudar de aba (`Ao Vivo`, `Filmes`, `Séries`, `Favoritos`, `Listas`) |
| `D-Pad` / Analógico | Navegar entre categorias e itens |
| `ZL` / `ZR` | Avançar / recuar página rapidamente |
| `A` | Reproduzir item / abrir lista / executar ação |
| `X` | Pesquisar com o teclado nativo do Switch |
| `Y` | Adicionar/remover Favorito (ou editar `User-Agent`/`Referer` da lista na aba Listas) |
| `-` | Limpar pesquisa (ou apagar link guardado na aba Listas) |
| `+` | Sair da aplicação |

### Reprodutor
| Botão | Ação |
| --- | --- |
| `A` / `+` | Pausar / Retomar (ou tentar novamente em caso de erro) |
| `B` | Parar e voltar à lista |
| `Esquerda` / `Direita` | Recuar / Avançar 10 segundos (VOD) |
| `Cima` / `Baixo` ou `ZL` / `ZR` | Canal anterior / próximo |
| `L` / `R` | Diminuir / Aumentar volume |
| `-` | Silenciar (Mute) |
| `X` | Alternar proporção (`Ajustar`, `Preencher`, `16:9`) |
| `Y` | Adicionar/remover Favorito |

## Compilação automática (GitHub Actions)

O workflow em `.github/workflows/build.yml` usa a imagem oficial `devkitpro/devkita64:latest`, instala `switch-sdl2`, `switch-sdl2_ttf`, `switch-curl`, `switch-ffmpeg` e `switch-pkg-config` via `dkp-pacman`, compila com `make` e publica **`HajinTV.nro`** como artifact.
