# Créditos de terceiros

## Open Dynamics Engine (ODE)

Física da engine. Fonte: https://github.com/thomasmarsh/ODE no commit `0fe716b2aaf2bdfec47c919e44d6713e35cc1729`,
usada sob a licença BSD (o ODE é oferecido sob BSD ou LGPL 2.1+). Inclui a libccd (Daniel Fiser e colaboradores, BSD-3).

```
Open Dynamics Engine
Copyright (c) 2001-2007, Russell L. Smith.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

Redistributions of source code must retain the above copyright notice,
this list of conditions and the following disclaimer.

Redistributions in binary form must reproduce the above copyright notice,
this list of conditions and the following disclaimer in the documentation
and/or other materials provided with the distribution.

Neither the names of ODE's copyright owner nor the names of its
contributors may be used to endorse or promote products derived from
this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED
TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

### libccd

```
Copyright (c) 2010 Daniel Fiser <danfis@danfis.cz>, Intelligent and Mobile Robotics Group, Department of Cybernetics,
Faculty of Electrical Engineering, Czech Technical University in Prague. All rights reserved.

Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
following conditions are met:

 - Redistributions of source code must retain the above copyright notice, this list of conditions and the following
   disclaimer.
 - Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following
   disclaimer in the documentation and/or other materials provided with the distribution.
 - Neither the name of the University nor the names of its contributors may be used to endorse or promote products
   derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## Patch WASM/Emscripten do ODE

Autoria: **almusx**. Ramo Emscripten de `timer.cpp` e detecção de plataforma em `config.h`
(`musa-dev/patchs/ode/almusx_wasm_timer_patch.cpp` e `musa-dev/patchs/ode/almusx_platform.h.in`).

## strikewave: efeitos sonoros gravados

Arquivos em `musa-games/strikewave/audio/`. As três fontes estão no Freesound sob CC0 1.0 (domínio público); o crédito não é exigido.
Modificados: recortados, passados para mono 16 bits 44,1 kHz, filtrados, normalizados, com fade; `*_slow` esticados no tempo; `roll` virou loop.

| fonte | autor | arquivos gerados |
|---|---|---|
| [bowling ball hits pins, once](https://freesound.org/s/870830/) | CHallSmith | `strike1`, `strike1_slow`, `roll` |
| [bowling ball hits pins, several, distant](https://freesound.org/s/870831/) | CHallSmith | `strike2`, `strike2_slow`, `few1`, `few2`, `few3`, `knock1` a `knock7` |
| [B_2 bowling ball striking pins](https://freesound.org/s/441856/) | yarmonics | `strike3`, `strike3_slow`, `knock8` |

## Noto Sans

`musa-games/strikewave/fonts/noto-sans-latin1.ttf` é um subconjunto Latin-1 da Noto Sans Regular,
Copyright The Noto Project Authors, sob a SIL Open Font License 1.1 (https://openfontlicense.org).

## zlib-ng

Descompressão das entradas de jogos em `.zip`. Fonte: https://github.com/zlib-ng/zlib-ng na versão 2.2.5, sob a licença zlib.

```
(C) 1995-2024 Jean-loup Gailly and Mark Adler

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.

2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.

3. This notice may not be removed or altered from any source distribution.
```
