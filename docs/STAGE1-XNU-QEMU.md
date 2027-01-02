# Stage1, mini-UEFI, XNU e APFS em QEMU virt

Em 31/12/2026 o Stage1 compilado com EFI e XNUP incorporados chegou ao
launchd de diagnóstico (PID 1) nos quatro perfis. O Stage1 copia o XNUP,
carrega o PE e entrega o controle ao loader.efi pelo mini-UEFI local.
O teste não usa AAVMF, injeção de payload via QEMU nem o stub de Stage2
como critério de sucesso. O teste original do stub continua em make qemu.

## Reprodução no Linux ou WSL

Na raiz de hakios-cybert, com Python 3, LLVM 20, Make e QEMU AArch64,
reserve memória para uma VM de 6 GiB por vez. A árvore irmã
../upstream/hakios-xnu-kernel fornece arch/arm64/boot/{loader.efi,mkpayload.py}
e os auxiliares dos testes Python. Os arquivos locais kernel.bin e root.apfs
ficam em loader/mt6897/build/ios27-offline. Use apenas o APFS de diagnóstico
com os comandos sysctl e draw. O script aceita --boot e --images para
outros diretórios. Não execute make clean na árvore com imagens locais.

```sh
export PATH=/usr/lib/llvm-20/bin:$PATH
make test-cybert
for n in 1 2 4 8; do make test-stage1-xnu CPUS="$n" || break; done
```

Cada execução cria logs/stage1-*/serial.log e screen.ppm. As pastas
abaixo são locais e não acompanham o código.

| hw.activecpu | Pasta | hw.memsize (bytes) |
|---:|---|---:|
| 1 | stage1-gjqtox1h | 3421503488 |
| 2 | stage1-ptxlgxz9 | 3421503488 |
| 4 | stage1-ewp3g44m | 3421503488 |
| 8 | stage1-eocf_vef | 3421503488 |

Darwin 12377.121.6 montou Root em md0. A janela reivindicada começa
em 0xf4000000, tem 3264 MiB e deixa 3263 MiB para o XNU. A diferença
de 64 MiB em relação ao controle de 6 GiB com outro firmware em
[QEMU-MEMORIA](QEMU-MEMORIA-2026-12-31.md) é específica da configuração.
No teste EFI, Stage1 mantém só a CPU primária ativa para XNU iniciar as demais.

O Stage1 configura ramfb via fw_cfg e anuncia o modo por GOP. O comando
draw submeteu uma superfície BGRA 1125 × 2436 pelo MiniIOMobileFramebuffer.
A captura tem 916 × 2034 pixels e o framebuffer usa 3744 bytes por linha.
A largura par evita preenchimento extra no arquivo PPM observado com 915.
O teste verifica a dimensão, o tamanho dos dados e a diversidade de valores
dos canais. Não verifica a fidelidade de cada pixel. O loader mantém o modo
de firmware ao avisar que desconhece o endereço do framebuffer virtual.
Persistem avisos de afinidade do vm_pageout e de ROM vgabios-ramfb.bin
ausente no host. Os quatro testes produziram imagem e chegaram ao shell.

## Reservas e limites

Para examinar um DTB confiável do boot, use
`make audit-dtb DTB=/caminho/placa.dtb`. A ferramenta aplica os parâmetros
do perfil Cybert ao primeiro banco. PE=1 e XNUP=1 indicam que as áreas
cabem no banco sem atingir as exclusões identificadas. Não certificam o aparelho.
O leitor inclui /memreserve/ e os pares reg dos filhos de /reserved-memory,
inclusive intervalos sobrepostos e nós desativados por precaução. Arredonda
para páginas de 4 KiB. Reservas dinâmicas sem reg, tradução não trivial
por ranges e mais de 64 intervalos impedem o uso do mapa. O alocador
sequencial falha ao atingir uma reserva e não procura o próximo espaço.

Foram usados DTBs sintéticos e o DTB de virt. Falta o DTB efetivo do Edge
60 Pro após overlays. O teste da placa registra ID, máscaras de shaders
presentes e prontos e estado do MCU Mali com MMIO simulado. A execução em
virt não valida o painel físico, aceleração Mali ou a interface do iOS.
Nenhuma imagem de aparelho foi instalada.

## Segunda série de testes de 31/12/2026

O perfil padrão de tools/test_stage1_xnu.py usa agora
`vmcomp_ecluster=0 vmcomp_threads=2` somente na VM. Em osfmk/vm/vm_pageout.c
do XNU local, a preferência por núcleos E chama thread_soft_bind_pset_type
e também influencia a quantidade de threads. O segundo argumento solicita
duas threads, sujeitas aos limites do kernel conforme o número de CPUs.
O perfil de controle mantém os padrões do kernel.

```sh
python3 -B tools/test_stage1_xnu.py --cpus 8 --control
make test-stage1-xnu CPUS=8
```

| Perfil | CPUs ativas | Avisos de afinidade | Pasta em logs |
|---|---:|---:|---|
| Controle | 8 | 2 | stage1-s_ftu209 |
| Ajustado | 1 | 0 | stage1-dgqucipz |
| Ajustado | 2 | 0 | stage1-pye82zl9 |
| Ajustado | 4 | 0 | stage1-uh_pu5s9 |
| Ajustado | 8 | 0 | stage1-0oi1x2wy |

Em todos os casos hw.memsize retornou 3421503488 bytes. Os testes incluem
ps antes e depois de mmap, fork e shm. Cada comando espera o prompt para
evitar misturar o eco serial com a resposta. Uma mensagem assíncrona do
display depois do prompt parou a tentativa stage1-vf3qd1wa. A contagem de
prompts resolveu o problema na repetição com duas CPUs.

O novo metrics.json registra memória, CPUs, avisos e SHA-256 da captura.
Os cinco arquivos PPM coincidiram byte por byte com a referência da
primeira série. A comparação detecta mudanças no padrão draw, inclusive
quando uma nova versão altera a imagem intencionalmente. Não mede fluidez.
O aviso de ROM ausente continua no host. A inicialização por fw_cfg
e a captura funcionaram sem instalar a ROM.

## Entrada virtual e duas apresentações de imagem

A terceira série usa os mesmos comandos de execução. O teste ativa
virtio_input=1 e fornece tablet e teclado virtio via MMIO moderno. O
monitor QMP usa dois FIFOs locais, sem servidor TCP. São necessários
os comandos ioreg, input e draw do launchd de diagnóstico.

1. A consulta ioreg 12 precisa mostrar IOCoreSurfaceRoot e IOMobileFramebuffer.
2. O primeiro draw cria a superfície 1 e solicita o swap 1.
3. Depois de input 5 começar a esperar, o teste captura before.ppm e envia
   um arrasto diagonal do canto inferior esquerdo para o superior direito
   entre 25% e 75% de cada eixo, seguido de um toque no botão Home virtual.
4. O teste confere o relato do convidado em /dev/hakios-touch. O dedo 0
   começa em (16384, 49152), move-se até (49152, 16384) e é levantado.
   O botão Home precisa registrar pressão e soltura nessa ordem.
5. Outro draw precisa indicar a superfície 2 e o swap 2. As capturas
   before.ppm e screen.ppm devem coincidir com o padrão de referência.
   O relatório metrics.json contém os cinco eventos e os dois hashes.

A segunda imagem é solicitada pelo teste. A sequência verifica entrada
e saída na mesma sessão, sem demonstrar que uma aplicação gráfica
respondeu ao gesto. O APFS inspecionado em stage1-7kmmzmql tinha apenas
o executável de diagnóstico em /sbin. O teste não inclui SpringBoard,
o controlador Goodix ou a GPU Mali do Motorola.

Durante stage1-hh1ov18j ocorreu ENODATA ao ler o log ainda aberto em
/mnt/f. O teste passou a usar o diretório temporário da compilação para
ler a serial, copiando o log para logs/ somente após o fim do QEMU.

| Perfil | CPUs | Eventos | Avisos de afinidade | Pasta |
|---|---:|---:|---:|---|
| Ajustado | 1 | 5 | 0 | stage1-nhi8da80 |
| Ajustado | 2 | 5 | 0 | stage1-7wlugwsm |
| Ajustado | 4 | 5 | 0 | stage1-e_m3dnjb |
| Ajustado | 8 | 5 | 0 | stage1-4dydjiww |
| Controle | 8 | 5 | 2 | stage1-cbti0f0g |

## Painel interativo

No Windows abra Abrir-Painel.bat na raiz de hakios-cybert. Ele tenta a
janela GTK no WSL e abre a prévia offline se a execução falhar. Para a
prévia diretamente, abra out/Cybert.html. A prévia usa WebAssembly com
dados de exemplo fixos (4 CPUs e 3263 MiB), sem conexão com a VM.

No Linux/WSL com LLVM 20 e as dependências do Stage1 descritas acima:

```sh
make panel-preview
make test-panel CPUS=4
make panel-window CPUS=4
```

A prévia exige clang-20 e wasm-ld-20. O teste do convidado também usa
ld64.lld para compilar uma cópia temporária de tools/qemu-init da árvore
irmã. O adaptador em tools/cybert_panel.py depende da organização atual
de iokit.c e reutiliza o código de criação de superfície e de swap do
comando draw. Mudanças nessa fonte podem exigir revisão do adaptador.
O comando draw panel roda no launchd de diagnóstico do APFS temporário.
Os arquivos originais da árvore irmã e a imagem root.apfs ficam intactos.

O painel lê hw.activecpu e hw.memsize por sysctl. Toque em TESTAR,
arraste na grade e solte. As coordenadas estão na superfície lógica
1125 × 2436 e são limitadas à grade. O marcador verde indica contato
e o azul indica soltura. VOLTAR ou a tecla H retornam ao início.
Feche a janela para encerrar. A janela depende de WSLg ou outro servidor
gráfico compatível com GTK. Nesta sessão o GTK não iniciou.

O teste sem janela verifica oito capturas por execução, incluindo a cor
e a posição do marcador, restauração por Home, reabertura e VOLTAR.
Os arquivos PPM e serial.log estão em logs/ nas seguintes pastas.

| CPUs | Pasta |
|---:|---|
| 1 | stage1-i0tmwy2f |
| 2 | stage1-62pj7f0f |
| 4 | stage1-_edcl24o |
| 8 | stage1-t0t0ciqm |

Essa interface é um programa de diagnóstico do projeto. A renderização
é feita pela CPU em uma superfície BGRA. Os testes usam entrada virtio.

## Cobertura de toque em 64 áreas

O painel e a prévia offline destacam cada célula da grade 8 × 8 que
recebe uma amostra de toque. Repetir uma posição não aumenta o total.
O ponto na borda direita ou inferior pertence à última coluna ou linha.
Um movimento fora da grade limita o cursor à borda sem marcar uma célula
extra. O botão LIMPAR restaura a grade e o contador. A navegação por
VOLTAR ou Home inicia uma nova medição ao reabrir a grade.

O teste ampliado em logs/stage1-f48_27e7 com quatro CPUs verificou dez
capturas. Em 05-up.ppm apenas duas células foram atingidas por um salto
diagonal. Em 05-reset.ppm a tela é idêntica à grade vazia. A varredura
seguinte envia uma amostra em cada célula em zigue-zague e aguarda o
relato do convidado a cada passo. A imagem 05-complete.ppm passou na
verificação de cor no interior de todas as 64 células. São pontos da
grade virtual e não uma medição da precisão do sensor físico.

Use make panel-preview para testar a lógica em C e gerar out/Cybert.html.
Use make test-panel CPUS=4 para reproduzir a varredura no QEMU.

## Goodix Berlin-D em simulação

```sh
make test-goodix-events
make test-goodix-panel CPUS=4
```

O primeiro comando executa testes no host. O segundo inclui o primeiro e
inicializa o painel com --goodix. O teste original make test-panel mantém
a entrada direta virtio. Para uma sessão gráfica com GTK disponível,
use `python3 -B tools/test_stage1_xnu.py --window --goodix`.

O decodificador segue a convenção da árvore irmã
upstream/hakios-xnu-kernel/drivers/board/goodix.c. O primeiro byte de
cada contato tem o identificador nos quatro bits altos e o tipo nos quatro
baixos. Os tipos de caneta 1 e 3 são ignorados. IDs duplicados ou acima de
9 invalidam o relatório. O rastreador mantém um dedo principal durante o
gesto, inclusive quando a ordem dos registros muda. Se ele sair antes dos
outros, o painel recebe a soltura na última posição e aguarda um quadro
sem dedos para iniciar outro gesto. Quadros inválidos ou sem evento de
toque não alteram o estado. Não há temporizador de recuperação de perda
de relatórios nesta versão.

Em QEMU, o lançamento temporário converte a entrada virtio em pacotes
sintéticos com ID 7, com máximos de 1220 e 2712 assumidos para o modelo.
O rastreador devolve coordenadas normalizadas ao painel de um ponteiro.
Os botões continuam virtio. A grade 64/64 passou em logs/stage1-nrzpeoqd
(2 CPUs), stage1-_mapticn (4) e stage1-bg24zzvn (8). As três capturas
05-complete.ppm são idênticas. Na última posição, a conversão para a
resolução do sensor simulado e de volta altera Y de 1664 para 1665
na superfície lógica em relação ao teste direto.

A rotina cybert_goodix_spi_report foi exercitada separadamente no host
com FIFO simulado. Para dez contatos, lê 8 bytes de cabeçalho, blocos de
24, 24, 24 e 10 bytes e relê o cabeçalho. A comparação detecta mudanças
do cabeçalho e não garante uma leitura atômica. O corpo ainda precisa
passar por cybert_goodix_parse_frame ou cybert_goodix_event. O teste
injeta falhas nas seis transferências. O código de transporte SPI não
integra o APFS de diagnóstico.

A validação física continua pendente. É preciso confirmar no controlador
da unidade os máximos dos eixos, orientação, endereço e estabilidade dos
relatórios entre transferências, além do tratamento de IRQ e confirmação
de leitura. O teste não configura GPIO, alimentação ou registradores reais.


## Revalidação de 8 CPUs (2026-12-31)

O operador executou make test-cybert no WSL; todos os modelos/MMIO e
testes de integração no host passaram. Os logs locais das execuções
seguintes foram conferidos:

- stage1-jeyh4k6p: make test-stage1-xnu CPUS=8 passou. metrics.json
  registra 8 CPUs ativos, 3421503488 bytes de RAM, 0 avisos de afinidade
  e correspondência do framebuffer com a referência.
- stage1-ti4mn8aw: make test-goodix-panel CPUS=8 passou por down,
  move, up, clear, 64 células, Home, reopen e back. A captura final
  tem o mesmo SHA-256 da execução anterior de 8 CPUs.
- stage1-q6i9gpwp: make panel-window CPUS=8 abriu a interface e o
  operador apresentou a grade completa (64/64). Esta sessão usa
  entrada virtio direta; o teste automatizado anterior usa Goodix
  sintético.

O aviso de ROM vgabios-ramfb.bin ausente apareceu nos três comandos,
mas não impediu os resultados acima. Não foi verificada a operação
do sensor físico ou a aceleração Mali. A recuperação do slot B
continua pendente conforme SLOT-RECOVERY-2026-12-31.md.


## Interface: Gráficos e Ajustes

O painel de diagnóstico ganhou duas telas próprias. Gráficos informa a
GPU alvo Mali-G615 MC6 e o renderizador atual CPU/RAMFB; QEMU virt não
expõe a Mali física. Ajustes permite alternar o destaque branco e a
exibição das coordenadas de toque. As preferências duram apenas a sessão.
Home e Voltar retornam ao sistema; a grade existente continua disponível.

O driver de leitura Mali classifica snapshots como indisponíveis,
inconsistentes, aguardando blocos, falha de MCU ou blocos prontos. O
estado de blocos prontos não confirma firmware, MMU, filas ou execução
de shaders. Não foram adicionadas escritas MMIO de GPU. O board-init
expõe flags de blocos prontos e falha do MCU independentemente do layout
do framebuffer. O teste QEMU inclui navegação e alternância de ajustes.

Para reproduzir no WSL: make test-cybert, make panel-preview e
make test-goodix-panel CPUS=8. Para abrir a janela: make panel-window
CPUS=8. A recuperação física continua suspensa enquanto o slot B não
for validado.


### Revalidação das novas telas (2026-12-31)

O operador executou make test-cybert e make test-goodix-panel CPUS=8
com todos os testes aprovados. A execução stage1-nkwk47h8 registrou
GPU e Ajustes no console e produziu 18 capturas. Comparação SHA-256
offline confirmou retorno idêntico ao sistema, restauração dos ajustes
e cinco estados visuais distintos. A execução stage1-52jwzt9r também
abriu a janela interativa. O aviso de vgabios-ramfb.bin não impediu
a validação. A aceleração física do Mali e o touch físico permanecem
não verificados; a GPU não foi inicializada no aparelho.
