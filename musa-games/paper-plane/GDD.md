# Paper Plane: GDD de iluminação, ciclo dia/noite e clima

Estado do que existe (feito) e do que está planejado (a fazer). Os números ficam em `source/tuning.wren`.

## Feito

- **Sol/lua dinâmicos** (`source/daycycle.wren`, classe `Sky`): hora do dia a partir de `Game.time`. Sol de 6h a 18h (azimute 110° → -110°, elevação até `sunMaxElevation`), lua no resto (`moonMaxElevation`, `moonStrength`).
- **Paleta por hora** (9 keyframes): céu = neblina, cor do sol/lua, ambiente (céu), luz de rebote do chão, início/fim da neblina. Nascer do sol rosado, tarde alaranjada, crepúsculo roxo, noite azul.
- **Acelerar o ciclo**: `Tuning.timeSpeed` (multiplicador), `Tuning.dayLength` (segundos para 24 h), `Tuning.dayStart` (hora inicial), `Tuning.fixedHour` (>= 0 congela a hora).
- **Neblina e alcance**: à noite a neblina fecha (70 m) e o alcance de desenho das árvores cai junto, então bem menos árvores (de ~220 para ~50 instâncias).
- **Nublado**: `Tuning.overcast` (0 a 1) dessatura céu, sol e ambiente, derruba o sol em 65% e encurta a neblina em 30%.
- **Sombras projetadas** (engine, `world/shadow.*`): árvores, pedras e nuvens por `Scatter.shadows(força, alcance)`, silhueta real do avião com `Draw.shadowActor`. A direção segue o sol/lua a cada quadro e a força vem da razão sol/(sol+céu), então à noite quase some.
- **Faces das árvores**: `facet()` (normais por face, orientadas para fora), `paintLeaves`/`paintBrown` (cor única) e `shade()` (gradiente de oclusão na base).
- **Impostores** são assados com a luz da hora de carregamento e recebem só um fator de brilho/cor por canal quando a luz muda. A direção das faces deles não acompanha o sol.

## A fazer (não coube)

1. **Lua visível e estrelas**: disco/halo no céu na direção da luz (billboard na camada de blend, sem teste de profundidade) e pontos de estrela com alfa pela noite.
2. **Vagalumes**: partículas com glow aditivo (quads com gradiente radial, sem textura), só à noite, em órbitas lentas perto do avião. Orçamento: máx. ~60 quads.
3. **Orvalho e borrão**: bloom barato (render em baixa resolução + blur) é caro no Mali-400. Alternativa: halo aditivo nos vagalumes e um anel de neblina de chão (quads translúcidos) ao amanhecer.
4. **Impostores noturnos**: rebake com luz da hora em etapas (um tipo por quadro) ou um segundo atlas para a noite com troca por fator.
5. **Clima dinâmico**: `overcast` variando devagar por ruído (determinístico, a partir do tempo), chuva fina como partículas.
6. **Sincronia de multiplayer**: hoje o relógio vem de `Game.time`, que não entra no estado salvo. Visual apenas, mas jogadores diferentes podem ver horas diferentes. Guardar a hora no `save()`.
7. **Sombras**: stencil para união sem acúmulo (precisa de buffer de stencil no host), sombra de contato na base do tronco, esconder sombras de árvores fora do cone da câmera.
8. **Janela de lanterna/faróis** do avião à noite (luz pontual falsa: disco aditivo no chão).
