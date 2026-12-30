# Handoff: musa-engine, paper-plane e Mali-400

Nada foi commitado. Branch `develop`, main `main`. Regras do projeto: sem comentários no código, camadas separadas (libretro, engine 3D, multiplayer), C++23, build com zig.

## 1. Build, testes e deploy

- Builds: `cmake --build build_desktop -j`, `build_armv7_neon_hf` (TV) e `build_aarch64`.
- Testes: `./build_desktop/musa_tests` deve imprimir `all passed`. Eles abrem o jogo paper-plane, rodam 600 frames, salvam, carregam e confirmam que o estado é idêntico (rollback e join de netplay).
- Rodar no desktop: RetroArch com `build_desktop/lib/musa_libretro.so` e `musa-games/paper-plane/musa.toml`. Os scripts Wren são lidos direto do repositório, sem recompilar.
- Captura de teste: RetroArch sob xvfb com `--max-frames=N --max-frames-ss --max-frames-ss-path=...`. A variável `MUSA_SHOT=<ppm>` captura o FBO do GL, mas isso não é o que vai para o HDMI.
- TV: `zedia@10.42.0.249`, Zaper STB armv7l com Mali-400, usuário root, ssh restrito.
  - Envolver comandos remotos em `sh -c '...'`. Não existe `timeout` no destino.
  - tar sobre ssh nunca termina: confira o tamanho do arquivo e mate o `tar x` que sobrar.
  - Só um `core` roda por vez (porta 8080). Mate todos os `bin/core` (`ps | grep bin/core`) antes de reiniciar.
  - Arquivos em `/opt/zedia/packages/musa/`: `libretro/musa_libretro.so`, `roms/paper-plane/` e `run.sh`.
  - Reinício: `nohup run.sh > /tmp/musa.log 2>&1 < /dev/null &`. O log fica em `/tmp/musa.log` (use `grep -a`).
  - As linhas `perf:` só saem com `MUSA_PERF=1` no ambiente (a cada 300 quadros). A partida leva ~30–60 s para começar. Ex.: `MUSA_PERF=1 nohup run.sh > /tmp/musa.log 2>&1 < /dev/null &`.
  - A URL do jogo é `libretro+musa://paper-plane/musa.toml`. A resolução da TV vem de `musa-resolution` no toml.
  - A sessão ssh interativa do usuário (pts) é dele, não mexer.
- Estado atual: a TV está com a versão de 15/dez (impostores 16 ângulos de 256 px e 16 níveis de silhueta, tronco de cor única, regra de ângulo 52° para 2D, retorno suave do avião e tela de carregamento). O desktop tem duas coisas a mais: o impostor centrado no pivô do tronco e a margem de visibilidade que soma a altura da árvore. O usuário disse que a versão da TV estava "bem boa", e eu ofereci subir o estado atual para comparar. Isso ainda não foi feito.

## 2. Mali-400: o que aprendi

- **Limites:** GLES 2.0, sem instancing, ALU de fragmento fraca e gargalo no fill-rate. O 1080p custa muito.
- **Medidas:** chão sozinho ≈ 4 ms em 1080p. Fog por fragmento ≈ 4 ms. Cena vazia (chão + avião) ≈ 52 fps.
- **O que ajuda:**
  - Fog no vertex shader (`MUSA_FOG`).
  - Fragment shader mínimo.
  - Shader `Flat` automático para meshes sem textura.
  - Ordenar opacos de frente para trás (early-Z).
  - Poucos draw calls.
  - Evitar `discard` e overdraw de alpha.
- **Alpha da placa:** o host compõe o alpha do FBO, então pixel com alpha 0 aparecia preto na TV (só na placa, não no desktop).
  - O renderer faz `ColorMask(1,1,1,0)` depois do clear e restaura `ColorMask(1,1,1,1)` no fim de `Renderer::render`. Esquecer de restaurar faz o vídeo sumir.
  - O atlas dos impostores usa RGB565, sem bit de alpha.
- **Texturas:** o máximo seguro é 4096. O atlas atual é 4096×2048 RGB565 (≈16 MB). A placa tem ~100 MB.
- **Referências de FPS em 1080p (TV):** 25 no início da sessão, ~39 no melhor momento, ~33,7 hoje. O usuário aceita ~30–40 e quer o mais perto possível de 60.
- **Impostor:** em 1080p uma árvore a 100 m ocupa centenas de pixels, por isso 112 px por ângulo ficava grosso. Hoje são 256 px.

## 2b. Opções do core (`[core.options]` do musa.toml)

- `musa-resolution="960x540"`: tamanho do FBO, que o host estica para a tela. Medido na TV (dia, 1080p de saída): 1080p 31 fps, 720p 44, 540p 51.
- `musa-filter="nearest|bilinear"`: filtro da textura do FBO do host (o core ajusta, custo zero). Também aparece no menu do frontend.
- `musa-color="32bpp|16bpp"`: 32bpp = RGBA8888, 16bpp = RGB565. Só tem efeito com o host novo do `core-native-desktop` (FBO criado conforme o pixel format negociado). Medido: 1080p RGB565 38,5 fps contra 31,4.
- `musa-workers`, `musa-hot-reload`: como antes.
- Variáveis de ambiente: `MUSA_PERF=1` liga o log `perf:` e o formato do FBO do host; `MUSA_SHOT`/`MUSA_SHOT_FRAME` capturam o FBO.
- Benchmarks em `musa-games/paper-plane/bench/` (`bench4_upscale.csv`, `upscale_1080p_540p.svg`). Um upscale feito dentro do musa (FBO interno + passe de tela cheia) foi testado e removido: ficou em ~34 fps, pois soma um passe de 1080p ao passe do host.

## 3. Engine (`include/musa-engine/**`, `musa-engine/<camada>/`)

- **Vértice (28 B):** `float pos[3]`, `int8 normal[4]` (o `normal[3]` é o peso de balanço do vento), `float uv[2]`, `u8 color[4]`. Índices u16 (máximo ~65k vértices por mesh transitória).
- **Shaders embutidos** (`assets/library.hpp`): `kShaderCutout=0xFFFFFF01`, Billboard `..02`, BatchBillboard `..03`, Terrain `..04`, Ground `..05`, Flat `..06`, Hud `..07`. Em Wren: `Shader.cutout/billboard/terrain/ground`.
- **Iluminação** (`render/shader_source.cpp`): `lighting_prefix()` guarda a luz direcional + ambiente por vértice (`Draw.light(direction, color, ambient)`). O fog é `MUSA_FOG(depth)` no vertex shader: `v_color.rgb *= 1-f; v_add = u_fog_color*f`. O fragment faz `texture*v_color + v_add`.
  - Não existe sombra nem oclusão de ambiente. A vinheta é um anel com blend (`Draw.vignette(força)`) no passe de blend.
- **Cor dos modelos:** vem da cor por vértice (e textura, se houver).
  - `model.paintBrown(cor)` (`Model.paint_`) pinta de uma cor única os vértices marrons (r > 1.15·g e r > 1.2·b). A copa ainda não tem equivalente.
  - O bake dos impostores usa `BakeLight` fixa (direção, cor e ambiente da cena no momento do bake).
- **Terreno:** `world::Terrain{amplitude, wavelength, seed, step}` com 3 senos. `height()` na CPU interpola na grade de `step` para bater com a malha do chão, e o GLSL tem `musa_height`. Em Wren: `Terrain.set({...})` e `Terrain.height(x,z)`.
- **Scatter** (`world/scatter.*`), instâncias procedurais por hash (célula, slot) com cache e rejeição por espaçamento.
  - Opções por `Scatter`: `cell, density, perCell, layer, bands, tightness, altitude, lods(near,far), impostors, jitter, spacing, band, tilt, trunk, thin(halfWidth, keep), flat(band, degrees), clearing()`. A configuração vai ao nativo como lista de 20 números (`keys_` em `musa-assets/wren/musa.wren`, `scatter_configure` em `bindings.cpp`).
  - **Colisão:** discos verticais por faixa de altura. `trunk` (fração) mantém só a parte de baixo.
  - **Troca 3D/2D:** 3D até `lod_far` (com fator `kAheadBoost=1.25` na direção da câmera). Vira 2D se estiver além disso, se `|x| > flat_band`, ou se estiver a mais de `kAsideMin=14 m` e fora do cone `flat_cosine`.
  - **Visibilidade:** `Scatter::draw(range, cone, inner)`. A margem agora soma a altura da árvore (`billboard_height`).
  - **Impostores:** 16 ângulos × 256 px por célula, linhas no atlas, silhueta de 16 níveis desenhada como polígonos em UM mesh transitório por Scatter com `kShaderBatchBillboard` (sem `discard`).
  - **Atlas:** o bake roda na CPU (`assets/bake.cpp`) e cada Scatter tem seu atlas.
- **Runtime/core:**
  - `retro_run`: se há 1 jogador e o quadro demorou mais que 1.5/60 s, roda até 4 passos de física com o mesmo input. Com mais de 1 jogador roda sempre 1 passo (determinismo do netplay).
  - Log `perf:` (com `MUSA_PERF=1`) a cada 300 quadros, com vértices estáticos e enviados, KB por frame e árvores 3D/2D, e HUD (`Draw.hud()`): FPS amarelo, instâncias desenhadas em ciano.
  - O determinismo vem de math float32 SIMD com sin/cos fdlibm. Wren `tan/atan/pow/log` ainda usam libm (para tan, use sin/cos).
- Código ainda no repositório mas sem uso: `assets/simplify.*` (meshopt), `Model.grass`/`Grass`, `Draw.bar`.

## 4. Jogo `musa-games/paper-plane/`

- **Arquivos:** `source/game.wren` (loop, câmera, carregamento), `source/scenery.wren` (cenário), `source/tuning.wren` (todos os números), `source/phisics/plane.wren`. Assets: `assets/low_poly_tree_pack/scene.gltf` e `assets/trees_catalog.png`.
- **Cenário:**
  - Parque de 6 tipos de árvore em 3D perto e impostor longe (pinheiros 6 e 7 foram removidos de vez).
  - Pedras inclinadas (`tilt`), nuvens altas, chão `Shader.ground` com gradiente.
  - Árvores com tamanho 0.55–1.9× e tronco de cor única (`Tuning.trunkColor`).
  - Carregamento em etapas (uma árvore ou nuvem por `update`) com cubo girando e barra (`_scenery.ready`, `step()`, `finish()`). `load()` chama `finish()` para o join de netplay.
- **Avião:**
  - Escala 0.42, raio de colisão 0.3.
  - Batida em tronco ou pedra reinicia o avião no início (z=0, altura inicial), com `crashes++`.
  - Corredor ±26 m com empurrão suave a partir de 60% do corredor (`driftBack`).
  - Inclinação volta devagar (`bankReturn`) e o deslize lateral tem inércia (`driftInertia`). O `_drift` entra no estado salvo.
- **Câmera:** `Camera.setTarget(plane, Vec3(0,1.3,-4))`, FOV 48. A colisão de câmera foi removida e ela pode entrar nas copas.
- **Constantes de câmera/render no tuning:** `treeNear 110`, `treeRange 200`, `treeSpacing 1.2`, `treeCell 12`, `treeDensity 0.62`, `coreWidth 14`, `coreKeep 0.45`, `flatBand 30`, `flatAngle 52`, `vignette 0.85`, `groundCells 40`, `fogStart/End 50/205`.
- **Estado do multiplayer:** a tela de carregamento não é sincronizada entre jogadores e a física só roda depois do carregamento. Com dois jogadores conectados, isso pode dessincronizar. Salas e lobby não foram testados.

## 5. Para iluminação e cor (próximo trabalho do usuário)

- **Cores:** todos os valores de luz e céu estão em `tuning.wren` (`sunDirection`, `sunColor`, `skyLight`, cor do chão, cor do fog = cor do céu em `game.wren`).
- **Copa de uma cor só:** o usuário quer isso, como o tronco. O `Model.paint_` precisa de uma variante para verdes (ou um parâmetro de predicado).
- **Sombra dinâmica:** o usuário quer fazer depois da cor chapada. Opções discutidas, sem implementar:
  - Disco escuro sob árvores e avião (barato).
  - Escurecer cores de vértice na base do tronco e sob a copa.
  - Vinheta já existe.
  - SSAO não vale no Mali-400.
- **Impostores e luz:** os impostores são assados com uma luz fixa. Se a direção ou a cor da luz mudar, é preciso reassar (atlas por `Scatter`). Mudar a luz depois do carregamento deixa os impostores inconsistentes com o 3D.
- **Wind sway:** vem do `normal[3]` dos vértices. Os impostores não balançam e isso gera uma diferença pequena na troca.

## 6. Pendências

- Pop-in: conferir visualmente a margem de visibilidade e o centramento dos impostores na TV. Considerar histerese na troca 3D/2D.
- Desempenho: ~33,7 fps em 1080p na TV. Alavancas: `treeRange`, `treeNear`, silhueta (menos níveis) e custo do chão.
- Carregamento assíncrono com threads (ideia do usuário), mantendo a ordem determinística do atlas.
- Itens antigos: `Gate`/anéis, DSL de UI em Wren, CLI `musa-art`, texto no HUD, README do jogo, `tan/atan/pow/log` determinísticos, verificar aarch64 e wasm, testar salas e lobby.
