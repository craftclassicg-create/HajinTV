# HajinTV

Leitor de filmes, séries e listas **M3U / IPTV** em C++ para **Nintendo Switch** (homebrew `.nro`), que inicia com **visual claro limpo estilo Nintendo Switch OS** e permite escolher a **Versão Preto (OLED)** junto com o **sistema de cores personalizável (Roda de Cores + 8 cores rápidas)**, interface de séries e reprodutor clean inspirados no **Prime Video**, tradução completa **Português (Brasil)** e **Inglês (US)**, reprodução nativa com **FFmpeg + SDL2** e build automático no **GitHub Actions** (`devkitpro/devkita64`).

## Funcionalidades

- **Comunidade, Login/Cadastro, Comentários em Séries com Spoiler Parcial & Painel Admin (`v4.4.0`)**:
  - **Cadastro e Login**: exigidos ao tentar comentar em Séries ou enviar dicas na aba de **Feedback/Melhorias** (quem não está logado abre automaticamente o modal de Login/Cadastro).
  - **Comentários em Séries + Spoiler Parcial (`||trecho||`)**: marque apenas partes específicas do texto como spoiler — somente aqueles trechos ficam embaçados e, ao clicar/tocar, exibem o **Aviso de Confirmação (`Ver Spoiler` ou `Cancelar`)**.
  - **Denúncias & Filtro Automático de Palavrões**: embaixo de cada comentário há **`Denunciar Spoiler`** e **`Denunciar`** disponíveis para qualquer usuário; comentários com palavrões detectados automaticamente vão direto para a **Fila de Verificação do Administrador**.
  - **Painel Exclusivo do Administrador (`Login Admin`)**: visualize comentários sinalizados/denunciados, **aprove**, **exclua**, **marque spoiler**, **coloque tags** (`VIP ★`, `Verificado ✓`, `Fixado 📌`), **envie avisos**, aplique **penalidade por dias** (`1 / 3 / 7 / 15 / 30 dias` sem acessar comentários) ou **bana dos comentários** (o usuário continua assistindo normalmente!).
- **9 Layouts UI Completos Selecionáveis (`v4.3.0`)**:
  - Nova seção **`Layouts UI (9 Interfaces)`** em **Design & Cores** (além dos **12 Temas** e **10 Aberturas Welcome**): troque o **layout inteiro do aplicativo** entre:
    1. **`Padrão Neumórfico + Vitrine 3D ★`**
    2. **`Vision AnimeHub`** (Apple Vision Pro spatial glass + dock vertical roxo + Top 10 + Hero Banner + You might like)
    3. **`Spatial Cinema Pro`** (janelas duplas obsidian Vision Pro + `Who's Watching` + painel lateral `Trending now`)
    4. **`ColorSplit 4-Colunas`** (4 colunas vibrantes Azul/Amarelo/Vermelho/Verde expansíveis + painel direito branco)
    5. **`Horizonte Expedição`** (cenário aurora Borealis + cartões translúcidos expansíveis + barra de telemetria inferior)
    6. **`Lâminas Anime Slash`** (galeria clara + 5 lâminas diagonais inclinadas com personagens anime Nano Banana que expandem ao focar)
    7. **`Pastel Accordion 4-Cols`** (4 colunas pastel expansíveis com tipografia gigante atrás do pôster)
    8. **`Poster Magazine Stack`** (palco preto + cartões vibrantes estilo capa de revista com título gigante no topo)
    9. **`Cinema Glow 3D`** (brilho ambiente colorido atrás do pôster central + notas `★ 9.1` e temporadas)
- **Novo Design Padrão `Neumórfico 3D ★` — Todos os Elementos Esculpidos em 3D (`v4.2.0`)**:
  - **Neumorfismo 3D real em todo o app**: superfície porcelana fosca (`#E8ECF2`) com **iluminação dupla direcional** (luz branca suave no topo/esquerda + sombra cinza-azulada embaixo/direita) e destaque **Azul Periwinkle (`#7FA8F8`)**.
  - **Todos os 9 elementos nativos**: **Knob rotativo 3D** com arco de pontos, **Toggles OFF/ON côncavos**, **Slider horizontal 3D**, botões **`Primary`** e **`Secondary`**, **botões de ícone circulares/quadrados**, **barra `Search...` côncava**, **Checkbox `✓`** e **Card Element** com gráfico de barras.
  - **Galeria 4×3 simétrica com 12 estilos**: `Neumórfico 3D ★` (Padrão), `Preto OLED`, `Neo-Apple`, `Vidro Aurora`, `Bento Pop`, `Creme & Pink`, `Sakura Rosa`, `Nuvem Azul`, `Vidro Iridescente ✦`, `Futurista 3D ◈`, `Matcha Aris ✿` e `Switch Branco`.
- **Novo Tema Completo `Matcha Aris ✿` com Personagem Anime + Sunburst + Dock Kawaii (`v4.1.0`)**:
  - **11º estilo completo na Galeria 4×3 (`Design → Tema & Fundo`)**: não apenas cores — traz a **personagem anime pastel matcha completa** embutida no `.nro` (`romfs/themes/matcha_aris/`), **fundo animado Sunburst matcha/creme**, **avatar circular `+`**, **dock vertical branco de ícones**, barra sage **`Search...` + 3 barras**, selos **`LOVELY` & `CUTE`**, **cápsula vertical de 3 cores matcha + coração**, **bolha e faixa de zoom nos olhos**, **2 mini fotos de expressões** e assinatura **`Aris 06.`**!
  - Integrado no **Menu `(X)`**, **Abertura Welcome**, **Barra Superior**, **Catálogo** e **Pré-visualização ao Vivo em Design & Cores**.
- **Vitrine 3D com Zoom Lateral + Painel de Detalhes + Ranking + Temas (`v4.0.0`)**:
  - **Carrossel Coverflow 3D**: navegue lateralmente (`◀ / ▶`) pelas séries e filmes — o título selecionado **dá zoom para frente** enquanto os demais ficam empilhados nas laterais em profundidade.
  - **Painel Lateral Direito de Detalhes**: exibe automaticamente **descrição/sinopse**, **ano de lançamento**, **temporadas**, **episódios**, **nota do Ranking (★)** e ações **`[A] Assistir`** / **`[Y] Favoritar (+Ranking)`**.
  - **Catálogo separado em 12 temas**: `Destaques`, `★ Melhores`, `2026`, `Séries`, `Filmes`, `Desenho`, `Terror`, `Comédia`, `Ação`, `Animes`, `Doramas` e `Novelas`.
  - **Ranking & Busca de Melhores Séries**: favoritar impulsiona o título no Ranking e a aba **Buscar** agora conta com filtro e atalho **`★ Melhores Séries`**.
- **Capas Reais Automáticas em Séries, Filmes e Canais (`v3.10.0`)**:
  - **Exibição real de pôsteres e logos**: carrega automaticamente `tvg-logo` de listas **M3U/M3U8**, logos de **`canais.txt`**, capas oficiais **TMDB `w342`** de **`destaques.txt`** (`filmes-saimo.pages.dev`) e fallback gratuito via **TVMaze** para séries sem capa explícita!
  - **Engine assíncrona leve para Nintendo Switch (`PosterCache`)**: baixa e decodifica via **libcurl + FFmpeg** em segundo plano, salva cache no cartão SD (`sdmc:/switch/HajinTV/cache/posters/`) e mantém limite LRU de 48 texturas em RAM para 60 FPS constantes.
- **Novo Design `Futurista 3D ◈` (Amazing 3D UI/UX + Menu Espacial 3D) (`v3.9.0`)**:
  - **10º estilo exclusivo na Galeria 5×2 (`Design → Tema & Fundo`)**: fundo cósmico escuro com **grade em perspectiva 3D animada**, **retículos HUD sci-fi**, **cartões flutuantes com extrusão 3D neon** e **menu lateral `(X)` em pilha espacial 3D** com **holograma 3D wireframe rotativo**!
- **Novo Estilo `Vidro Iridescente ✦` (Glassmorfismo 3D) + Saudação Inteligente (`v3.8.0`)**:
  - **9º tema exclusivo na Galeria 3×3 (`Design → Tema & Fundo`)**: fundo pérola-lavanda com **orbes holográficos líquidos animados** (violeta, magenta, ciano e pêssego) brilhando suavemente através de **cartões de vidro fosco translúcidos** com reflexo especular branco e sombras lavanda.
  - **Saudação inteligente com o perfil do Switch no Catálogo**: exibe automaticamente **`Bom dia` / `Boa tarde` / `Boa noite, <Usuário>`** de acordo com o relógio do console.
  - **Abertura Vidro Fosco 3D**: ao usar o estilo de abertura Clean junto do tema `Vidro Iridescente ✦`, exibe um cartão de vidro fosco flutuando sobre um orbe holográfico líquido 3D.
- **Abertura Welcome Personalizada com Nome do Switch + 10 Estilos Anime (`v3.7.0`)**:
  - **Nome do usuário real do Nintendo Switch**: ao abrir o HajinTV, lê automaticamente o perfil ativo do console (`libnx account`) e exibe **`Bem-vindo <Usuário>`** (PT-BR) ou **`Welcome <Usuário>`** (EN) na tela de abertura.
  - **Fonte estilo sticker/bolha anime**: tipografia encorpada com sombra suave, halo branco espesso, contorno colorido e brilho no texto de abertura.
  - **10 estilos selecionáveis embutidos no `.nro` (`romfs/welcome/`)**: **`Switch Branco Clean`** + **9 banners anime exclusivos** (`Jardim Esmeralda ★`, `Idol Rosa & Estrela`, `Fada Matcha`, `Noite Gótica`, `Chibi Vintage`, `Mangá Clássico`, `Céu Estrelado`, `Doce Mel & Laranja`, `Sol Amarelo & Pinguim`), decodificados nativamente via **FFmpeg** com liberação automática de memória após a abertura.
  - **Nova seção `Abertura (Welcome)` na aba `Design`**: grade visual **5×2** com pré-visualização ao vivo (mostrando a arte real + seu nome do Switch) e botão **`[Y] Testar Abertura`** em tela cheia.
- **Galeria de 8 Estilos de Design (6 Novos Temas do Pinterest) (`v3.6.0`)**:
  - Mantém o **Switch Branco (Letras Pretas)** como padrão inicial e adiciona uma **galeria visual 4×2** em **`Design → Tema & Fundo`** com **8 estilos prontos** para alternar quando quiser: **`Switch Branco ★`**, **`Preto OLED`**, **`Neo-Apple`** (vidro lilás suave), **`Vidro Aurora`** (azul/índigo translúcido), **`Bento Pop`** (branco nítido + coral vibrante), **`Creme & Pink`** (creme acolhedor + rosa magenta), **`Sakura Rosa`** (nuvem branca + rosa sakura) e **`Nuvem Azul`** (céu pastel azul & rosa).
  - Todos os 8 estilos funcionam com a **Roda de Cores HSV**, **Cantos**, **Efeitos** e **Perfis Switch V1/Lite/V2/OLED**.
- **Design Nano Banana + Pinterest para Switch V1, Lite, V2 e OLED (`v3.5.0`)**:
  - **Otimização por modelo do Nintendo Switch** na aba **Design → Cantos & Efeitos → Tela do Switch**: **`Auto`**, **`Lite 5.5"`** (contraste reforçado para tela portátil menor), **`V1 / V2`** e **`OLED 7"`** (Preto Puro `#000000` real), com escala bilinear nítida tanto em **Portátil 720p** quanto em **Dock TV 1080p**.
  - **Polimento visual completo**: barra superior com pílulas flutuantes e sombras macias, **6 cards de categoria em degradê vibrante**, **transição suave Day ↔ Night** ao trocar entre Tema Branco e Preto OLED, **partículas flutuantes ambientais**, **indicadores de carrossel (`━━ • •`)** e botões **full-pill** com halo ciano no modal de atualização.
- **Sistema de Auto-Update Obrigatório + Abas Procurar Atualização & O que tem de novo (`v3.4.0`)**:
  - **Verificação automática ao abrir o app**: consulta `updates.json` no GitHub em segundo plano; quando há nova versão disponível, exibe a **janela de atualização obrigatória estilo Nintendo Switch** com **Novidades** e **Erros Corrigidos**.
  - **Escolha clara**: apertar **`Fechar`** fecha o aplicativo imediatamente; apertar **`Atualizar`** inicia o **download OTA direto do `HajinTV.nro`** (via GitHub Releases publicado automaticamente pelo GitHub Actions) com barra de progresso ao vivo (**velocidade KB/s**, **tamanho MB**, **%** e **ETA**), validação do cabeçalho binário **`NRO0`** e **reinício automático** na nova versão (`envSetNextLoad`).
  - **Aba `Procurar Atualização`** (`(X) Menu → Procurar Atualização`): mostra versão instalada vs servidor, status e busca manual instantânea.
  - **Aba `O que tem de novo`** (`(X) Menu → O que tem de novo`): histórico completo de todas as atualizações lançadas com novidades e erros corrigidos.
- **Aba Design estilo Nintendo Switch + Padrão Branco com Letras Pretas (`v3.3.0`)**:
  - **Inicia no padrão Nintendo Switch**: **Tema Branco** (`#FFFFFF` / `#F4F6F9`) com **Letras Pretas** (`#0C0E12`), **cantos arredondados**, **efeitos completos** e **Ciano Switch (`#10B8C8`)**.
  - **Aba dedicada `Design`** baseada no layout de Configurações do Nintendo Switch (menu lateral esquerdo com barra vertical ciano + painel interativo à direita + **Pré-visualização ao Vivo** sempre visível em baixo), permitindo personalizar e salvar em `config.ini`:
    - **Tema & Fundo**: `Branco (Letras Pretas • Padrão)` ou `Preto (OLED)`.
    - **Cores do Sistema**: **Roda de Cores HSV** interativa + **8 cores rápidas**.
    - **Cantos & Efeitos**: **Cantos** (`Suave`, `Arredondado`, `Ultra Redondo`), **Efeitos & Animações** (`Desligados`, `Suaves`, `Completos`) e **Brilho de Foco** (`Pulso Switch`, `Borda Limpa`, `Sombra 3D`).
    - **Idioma** (`Português BR` / `English US`) e **Restaurar Padrão** (`[-]`).
- **Interface 100% Arredondada (`v3.2.0`)**:
  - Todos os painéis, cartões, pôsteres, listas, episódios, modais do player, barras de progresso, barras de rolagem e o menu lateral flutuante (`(X) Menu`) agora possuem cantos suavemente arredondados (`fillRoundedRect` / `strokeRoundedRect`), sem nenhum bloco quadrado na interface.
- **Visual Claro por Padrão + Versão Preto (OLED) + Sistema de Cores (`v3.1.0`)**:
  - **Inicia no Visual Claro estilo Switch OS** (`#EBECEE` + branco puro + **Ciano Switch `#10B8C8`**), inclusive na tela de abertura (Splash Intro).
  - Na aba **Visual** (pelo menu `(X) Menu → Visual & Idioma`), o usuário pode escolher a qualquer momento entre **Claro (Padrão)** e **Preto** (OLED `#040508`) usando **`D-Pad` / `ZL`/`ZR` / `[Y]` / Toque**, mantendo integrado todo o **sistema de cores (Roda de Cores HSV + 8 cores rápidas)** nos dois temas e salvo no cartão SD (`config.ini`).
- **Design Nintendo Switch OS Clean + Menu Oculto Animado (`v3.0.0`)**:
  - **Barra superior minimalista de console**: 5 ícones circulares à esquerda com destaque ciano (`Catálogo`, `Ao Vivo`, `Eventos`, `Favoritos`, `Buscar`) e status nativo à direita (**`FPS:60`**, **relógio ao vivo**, **Wi-Fi** e **bateria real do Nintendo Switch** via `libnx psm`).
  - **Menu lateral oculto com animação (`(X) Menu`)**: fica escondido mantendo a tela limpa; ao pressionar **`[X]`** ou tocar em **`(X) Menu`** na barra inferior, o menu desliza suavemente pela direita com **borda ciano pulsante** no item focado e **cartão flutuante animado** ao lado explicando cada seção.
  - **Barra inferior com ícones circulares dos botões do Switch** (`(A)`, `(Y)`, `(R)`, `(-)`, `(X) Menu`).
- **Interface Moderna com Botões e Pílulas Arredondados (`v2.2.0`)**:
  - Renderizador nativo de cantos arredondados sem sobreposição de alfa (`fillRoundedRect` / `strokeRoundedRect`) aplicado em todas as abas, botões, pílulas de filtro, barras de pesquisa, selos (`AO VIVO`, `FILME`, `SÉRIE`, `FAV`), controles do player, botões de Pular Abertura/Resumo, tela bloqueada e notificações.
- **Aba Avaliar & Dicas de Melhoria (`Avaliar` / `Feedback`)**:
  - Permite dar **nota de 1 a 5 estrelas** (com feedback visual dinâmico), escolher o motivo (**Está ótimo!**, **Dica de melhoria**, **Reportar erro**, **Pedir recurso**), escolher a **área do app** (**Geral**, **Player**, **Catálogo**, **Ao Vivo**, **Visual**) e escrever comentários com o teclado nativo do Switch (`swkbdShow`).
  - Painel lateral com **média geral de satisfação**, histórico completo de avaliações e dicas salvas no cartão SD (`sdmc:/switch/HajinTV/feedback.tsv`) e suporte opcional a **Webhook (Discord / API)** (`[-]`) para receber feedbacks online em segundo plano.
- **Performance & Memória otimizadas para Nintendo Switch (`v2.0.0`)**:
  - **Cache LRU de texturas de texto + busca binária em `ellipsize`**: elimina travamentos de quadro ao rolar listas longas e limita o uso de VRAM da GPU.
  - **Busca sem alocação de memória (`scoreSearchMatchNoAlloc`) & índice EPG O(log N)**: pesquisar em **50.000+ títulos** e exibir o guia ao vivo sem engasgos.
  - **Economia agressiva de RAM**: libera buffers de vídeo/textura (~6+ MB) ao sair do player, elimina cópia de 20 MB ao abrir séries, descarta sinopses EPG não exibidas e limpa índices temporários logo após o carregamento (seguro até no Applet Mode).
  - **Cancelamento instantâneo de downloads (`CURLOPT_XFERINFOFUNCTION`)** ao sair do app e **suíte automatizada de testes de estresse com AddressSanitizer + UBSan** rodando no GitHub Actions.
- **Aba Buscar estilo SaimoTV (`Buscar` / `Search`)**:
  - Tela dedicada de busca unificada para pesquisar **Filmes, Séries, Animes, Doramas, Canais ao vivo e Eventos esportivos** de uma só vez usando o teclado nativo do Nintendo Switch (`swkbdShow`).
  - Seção **Buscas recentes** salva automaticamente no cartão SD (`sdmc:/switch/HajinTV/recent_searches.txt`) com chips clicáveis/navegáveis e botão **`Limpar`**.
  - Filtros instantâneos em pílulas (**Tudo**, **Filmes**, **Séries**, **Canais**, **Eventos** via `[ZL/ZR]` ou toque) e grade animada de resultados com abertura direta do filme, série ou canal ao vivo.
- **Aba Catálogo estilo On Demand (`Catálogo` / `Catalog`)**:
  - Hub unificado de **Filmes, Séries, Animes, Doramas, Novelas e Kids** com contagem total de títulos e barra de sub-navegação horizontal (`Catálogo`, `Filmes`, `Séries`, `Animes`, `Doramas`, `Novelas`, `Kids` + busca `[X]`).
  - **6 cards coloridos de Categorias**, fileira **Continue assistindo** (com barras de progresso e retomada automática) e fileira **Em alta** com pôsteres animados.
- **Aba Ao Vivo estilo SaimoTV (`Ao Vivo` / `Live TV`)**:
  - Reprodução do canal ao vivo ao fundo em tempo real com **painel lateral translúcido `Canais`** sobreposto à esquerda (contador `atual / total`, busca rápida `[X]`, pílulas de categoria `Todos`, `Favoritos`, `TV Aberta`, `Filmes`, `Esportes`, etc., e lista numerada de canais com **programa atual e barra de progresso real do EPG `epg.json`**).
  - **Barra inferior clean** com alternância de lista/tela cheia, Play/Pause, próximo canal, qualidade (`720p`/`1080p`), seletor de **`Fonte 1/N`** (`[-]`), indicador **`● AO VIVO`** e volume.
- **Aba Eventos estilo SaimoTV (`Eventos` / `Events`)**:
  - Grade de jogos e eventos esportivos ao vivo alimentada automaticamente pelo guia `epg.json` dos canais de esportes, organizada em **Ao vivo agora**, **Hoje mais tarde** e **Amanhã** com cabeçalho **Hero** da partida em destaque (`Time A x Time B`, liga, horário/`● AO VIVO` e canal).
  - Ao pressionar **`[A]`** ou tocar em qualquer card de jogo, o app vai direto para a aba **`Ao Vivo`**, seleciona o canal exato na lista `Canais` e inicia a transmissão ao vivo na hora.
- **Aba Favoritos estilo Streaming (`Favoritos` / `Favorites`)**:
  - Banner Hero cinematográfico no topo com detalhes da série, filme ou canal focado + contador (`X canais • Y filmes e séries`) e filtros em pílulas (**Tudo**, **Canais**, **Filmes e séries**).
  - Grade/fileira de **pôsteres verticais** com elevação animada, barrinha de progresso e suporte completo a **favoritar séries inteiras** (`[Y]` na lista de Séries ou botão `★ Favoritar Série` na página da Série).
- **Configurações — Listas e Conteúdo (`Config`)**:
  - Tela dedicada inspirada no **SaimoTV** para configurar os endereços de **Canais** (ex.: `https://canais-saimo.pages.dev/`) e **Filmes e séries** (ex.: `https://filmes-saimo.pages.dev/`), com botões **Apagar `[Y]`**, **Salvar e Carregar** e **Restaurar Padrão**.
  - Leitura nativa do formato de catálogo Saimo (`canais.txt`, `indice.txt`, `categorias.txt`, `filmes-*.txt`, `series-*.txt` e carga sob demanda de `series-*-*.txt`) **além** de listas `.m3u` / `.m3u8` por link ou cartão SD (`sdmc:/switch/HajinTV/`).
  - Troca automática para fontes de backup (`fallbackUrls`) no player caso a primeira fonte de um canal, filme ou episódio falhe.
- **Animações e Efeitos Visuais (60 FPS)**:
  - **Efeito de abertura (Splash Intro)** cinematográfico ao iniciar o **HajinTV** com anéis luminosos, revelação animada do logo **HAJIN TV** e varredura de luz na cor do tema.
  - **Efeito ao passar pelas abas**: indicador deslizante suave, brilho/sweep luminoso na aba selecionada e transição horizontal do conteúdo.
  - **Efeito ao selecionar e abrir séries**: elevação e brilho pulsante + shimmer no cartão focado, e abertura em cascata dos cards de episódios estilo Prime Video.
- **Histórico & Continuar Assistindo (`Histórico` / `History`)**:
  - Salva automaticamente a cada 10 segundos (e ao pausar/sair) exatamente onde você parou em filmes e séries (`sdmc:/switch/HajinTV/history.tsv`), igual Prime Video, Netflix e HBO.
  - Filtros **Continuar Assistindo**, **Todo o Histórico** e **Já Assistidos** (`✓`), com barras de progresso nos cartões de filmes, episódios e histórico.
  - Retomada automática do ponto exato onde parou (`[A]`) ou opção para assistir desde o início (`[Y]`).
- **Aba Visual (`Visual` / `Appearance`)**:
  - **Roda de cores com bolinha interativa** (analógico, D-Pad ou toque/arrastar na tela) + **8 cores rápidas** com pré-visualização ao vivo.
  - **Tradução instantânea** entre **Português (Brasil)** e **English (US)**, salva em `sdmc:/switch/HajinTV/config.ini`.
- **Experiência de Filmes e Séries estilo Prime Video**:
  - Agrupamento automático de episódios por **Série** e **Temporada** (`S01E01`, `T01E01`, `1x01`).
  - **Cabeçalho/aba no topo com o nome da série** e **faixa de episódios em baixo** com seleção de temporadas.
- **Player Clean e Completo (FFmpeg + SDL2)**:
  - **Botões normais de player** (`-10s`, `Play/Pause`, `+10s`, `Próximo`, `Som`, `Proporção`, `Favorito`, `Voltar`) + barra de progresso clicável por toque.
  - **Bloqueio de tela (`Bloquear`)** contra toques e botões acidentais (segure `B` ou toque no aviso para desbloquear).
  - **Pular Resumo (`Skip Recap`)** e **Pular Abertura (`Skip Intro`)** contextuais: aparecem automaticamente no momento do resumo ou da abertura (via capítulos embutidos ou janelas inteligentes de VOD) e **desaparecem imediatamente após pressionar `[ZR]` ou tocar no botão**.
  - **Nome da série no topo** e **gaveta horizontal de episódios em baixo** dentro do próprio player (`Baixo` ou botão `Episódios`).
- **Listas M3U diretas (sem usuário nem senha)**:
  - Por **link HTTP/HTTPS** ou **arquivo local** `.m3u` / `.m3u8` em `sdmc:/switch/HajinTV/` e `sdmc:/switch/HajinTV/lists/`.
  - Suporte completo a `User-Agent` e `Referer` (`#EXTVLCOPT`, `#EXTINF`, `#KODIPROP`, sufixos `|User-Agent=...&Referer=...`, globais e por lista).
- **Pesquisa com o teclado nativo do Nintendo Switch** (`swkbdShow`), insensível a maiúsculas e acentos.

## Estrutura do projeto

```text
HajinTV/
├── .github/
│   └── workflows/
│       └── build.yml      # Compilação automática com devkitpro/devkita64 e artifact HajinTV.nro
├── source/
│   ├── m3u.hpp            # Parser M3U, libcurl, User-Agent/Referer, séries/temporadas e config
│   ├── player.hpp         # Player FFmpeg + SDL2 com capítulos (Recap/Intro) e seek absoluto
│   └── main.cpp           # UI, aba Visual (roda de cores + PT-BR/EN), Séries e Player Prime Video
├── Makefile               # Build libnx + switch-pkg-config (SDL2, SDL2_ttf, libcurl, FFmpeg)
└── README.md
```

## Controlos Principais

### Navegação e Aba Visual
| Botão | Ação |
| --- | --- |
| `L` / `R` | Trocar de aba (`Ao Vivo`, `Filmes`, `Séries`, `Favoritos`, `Listas`, `Visual`) |
| `Analógico` / `D-Pad` | Navegar (ou mover a bolinha na roda de cores na aba `Visual`) |
| `ZL` / `ZR` | Avançar/recuar página (ou alternar seção na aba `Visual`) |
| `A` | Reproduzir / abrir série / aplicar cor ou idioma |
| `X` | Pesquisar com o teclado nativo do Switch |
| `Y` | Favorito (ou editar `User-Agent`/`Referer` na aba `Listas`) |
| `+` | Sair do aplicativo |

### Reprodutor Clean
| Botão | Ação |
| --- | --- |
| `A` / `+` | Executar botão focado / Pausar e retomar |
| `Esq` / `Dir` | Navegar pelos botões do player (ou recuar/avançar 10s com HUD oculta) |
| `Baixo` | Abrir faixa de **Episódios** em baixo (estilo Prime Video) |
| `ZR` | **Pular Resumo** / **Pular Abertura** quando o botão aparecer (ou próximo episódio) |
| `-` | **Bloquear tela** (segure `B` para desbloquear) |
| `L` / `R` | Diminuir / Aumentar volume |
| `X` | Alternar proporção da tela (`Ajustar`, `Preencher`, `16:9`) |
| `Y` | Adicionar/remover Favorito |
| `B` | Fechar faixa de episódios / Voltar |

## Compilação automática (GitHub Actions)

O workflow em `.github/workflows/build.yml` compila automaticamente no contentor `devkitpro/devkita64:latest` e publica **`HajinTV.nro`** como artifact **`HajinTV`**.
