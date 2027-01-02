# Objetivo do port: iOS 27.2 (24B119) em Cybert

O objetivo confirmado é executar o userland original do iOS 27.2,
usando o kernel XNU adaptado ao Motorola Edge 60 Pro (MT6897) e os
componentes de compatibilidade do HakiOS. O painel de diagnóstico
é uma ferramenta de validação de hardware e entrada, não a interface
final nem um novo sistema operacional.

## Inventário da imagem local

Manifesto e diretório ZIP conferidos em 2026-12-31; os tamanhos abaixo
são os tamanhos dos membros no arquivo, não do APFS final.

| Componente | Bytes |
|---|---:|
| OS (AEA) | 8522825728 |
| Cryptex SystemOS (AEA) | 2415919104 |
| Cryptex AppOS | 16777216 |
| KernelCache | 21269656 |
| DeviceTree | 48941 |

Produto iPhone14,3, build 24B119, duas identidades de instalação
confirmadas com os mesmos componentes essenciais. O pacote não foi
extraído nem autenticado no momento desta inspeção.

## Evidência atual

- O kernel XNU local executa o APFS de diagnóstico (4 MiB), com
  comunicação, framebuffer e eventos de entrada simulados em QEMU.
- O ambiente iOS da IPSW não está preparado/validado. O XNU local
  é 12377.121.6; a presença do kernelcache na IPSW não significa que
  ele executa diretamente no MT6897.
- A janela residente máxima calculada com os limites atuais do loader
  é 7040 MiB; é um teto teórico, não uma alocação verificada. O espaço
  do APFS final e do kernel deve ser medido. O tamanho do AEA não
  equivale ao tamanho da imagem APFS adaptada.
- O upstream documenta execução de 24B119 em QEMU com arquivos de
  outro produto (iPhone12,1). O resultado não comprova compatibilidade
  do iPhone14,3 nem do MT6897.
- O slot B não é um caminho de recuperação válido no estado observado;
  ver SLOT-RECOVERY-2026-12-31.md.

## Preparação local (sem flash)

O script local-ios27-qemu-prep.sh, na raiz do workspace, foi corrigido
para a IPSW 27.2. No WSL, executá-lo sem argumentos confere a imagem e
as ferramentas. Com --prepare, apenas após conferir as dependências,
ele usa a ferramenta upstream de preparação local em uma pasta inédita
na área Linux do usuário (fora do Git e da partição Windows).

O verificador tools/cybert_ios27.py --tree confere o manifesto, a versão
do rootfs, a estrutura mínima de cryptex, launchd, dyld e DeviceTree.
Ele não verifica assinaturas ou compatibilidade binária. As ferramentas
Python passaram nos testes locais; o shell WSL não estava acessível
nesta sessão e a execução integral da preparação permanece pendente.

## Etapas de integração

1. Confirmar a preparação da árvore da build 24B119.
2. Inventariar os artefatos resultantes e alinhar o toolchain e os
   componentes de userland do upstream com a placa Cybert, sem
   reutilizar firmware ou endereços específicos de Qualcomm.
3. Preparar e medir uma imagem APFS de prova do userland real, distinta
   do APFS sintético. Conferir os requisitos de memória do loader.
4. Criar a rota de teste em QEMU com a imagem real e capturar evidências
   de launchd e dos serviços iOS. O smoke test atual exige o shell
   sintético e não é um teste de iOS completo.
5. Integrar o hardware físico progressivamente após o plano de
   recuperação do telefone ser verificado. Manter a IPSW, bibliotecas
   proprietárias e imagens geradas fora do Git.

Sem gravações no aparelho nesta etapa.


## Confirmação da preparação local

O operador confirmou ipsw 3.1.764 e o unpack completo da build 24B119.
A saída informa rootfs 17 GiB, Cryptex OS 7,2 GiB, Cryptex App 22 MiB,
130 entradas de var.skel e DeviceTree preparado. O verificador da árvore
passou. Trata-se de evidência do terminal do operador; não houve acesso
direto à pasta ext4 nesta sessão.

O script local-ios27-build-bootstrap.sh na raiz do workspace prepara
cinco programas abertos de bootstrap do upstream em um diretório novo,
separado da árvore iOS, com o toolchain Cybert já registrado. Ele valida
o tipo Mach-O ARM64 e a versão da árvore, mas ainda não foi executado
no WSL. A compilação não comprova a execução do userland. Os endereços
dependentes do cache de SpringBoard precisam de validação específica
para iPhone14,3 antes de utilizar ajustes de compatibilidade.

## Bootstrap e inventario do cache confirmados pelo operador

Os cinco executaveis ARM64 Mach-O do bootstrap foram compilados e o
ldid foi instalado no WSL. O censo do cache local do iPhone14,3 informou
82 membros, 6255640576 bytes, 107 mapeamentos, 4767 imagens, 4818 secoes
executaveis e 36 mapeamentos TEXT_STUBS. Foram classificados 34278023
candidatos PAC regravaveis e 804472 outros candidatos, dos quais 776454
AMX. O censo nao comprova que essas instrucoes serao executadas.

O script local-ios27-cache-prepare.sh prepara uma copia experimental
separada, verifica espaco, identidade e tamanho dos membros, registra
SHA-256 de origem e destino e repete o censo. O script nao foi executado
nesta sessao, porque o WSL nao esta acessivel ao agente. A transformacao
nao equivale a autenticidade Apple, nem a um boot do iOS. A integracao
APFS e os testes de userland real permanecem pendentes. Sem flash.

O operador confirmou o preparo do cache em copia: zero candidatos PAC
regravaveis nas secoes inventariadas, 804472 outros candidatos e 381013
hashes de paginas recalculados nos 82 CodeDirectories. SHA-256 dos
originais verificado. Nao equivale a um cache autenticado pela Apple.

local-ios27-build-min-apfs.sh prepara o APFS minimo com o builder do
upstream, a copia verificada do cache e stage0. Os originais permanecem
separados; a compressao usa um worker em copia local para limitar RAM.
O script verifica geometria e teto residente teorico, nao instala nem
inicializa o iOS. Stage0 exige tambem a segunda imagem APFS (/dev/md1).

O operador confirmou system-min.apfs: 2178969600 bytes, 531975 blocos
de 4096, 111 arquivos, 39 diretorios e 59 links. Os hashes de launchd e
dyld originais permaneceram inalterados. Geometria e teto teorico OK.
local-ios27-qemu-userland-smoke.sh prepara o APFS de bootstrap e testa
comandos reais presentes no volume minimo, via QEMU offline de 6 GiB e
8 CPUs. A posicao residente e exclusiva do QEMU, baseada no log anterior
f4000000 / cc000000; nao e um endereco validado no telefone. O script
nao inicia launchd.darwin, servicos de conta ou interface. Resultados
positivos sao exigidos antes de concluir execucao de userland real.

O primeiro QEMU de userland (qemu-userland-ycZI7sL8) excedeu 300 s sem
mensagens seriais. Bootstrap APFS e XNUP foram gerados, nao houve
confirmacao da entrada do Stage1. qemu_resident_probe.py troca a injecao
por dispositivos raw-loader por RAM esparsa respaldada por arquivo, QMP
pausado e leitura de tres amostras fisicas antes de cont. Reutiliza as
imagens existentes, registra stdout serial e erros de inicializacao
separados e remove apenas a copia temporaria de RAM ao encerrar.

O teste qemu-resident-1pd6drqp confirmou QMP, tres amostras APFS,
Stage1, XNULOADER, os 8 nucleos, dispositivos md0/md1 e montagem de
System. O PID 1 entrou em libignition e saiu com erro 22: failed to
query hardware target. Nao houve execucao confirmada de df ou ps.
O wrapper LLVM descarta -static; antes so se validava MH_EXECUTE,
insuficiente para provar um bootstrap estatico. Corrigido o script de
bootstrap para o mesmo fluxo ld64.lld/place-kernel --program do QEMU
de diagnostico, verificando LC_UNIXTHREAD e ausencia de comandos dyld.
local-ios27-retry-static.sh recompila stage0/init/child abertos, prepara
identidade da DeviceTree da IPSW local e recria as duas imagens em nova
pasta, preservando os APFS anteriores e os originais. Nao executado no
WSL pelo agente; o proximo log deve confirmar init e os comandos reais.

O retry estatico static-retry-Cm6L3rrh confirmou a causa anterior:
LC_LOAD_DYLINKER e LC_MAIN presentes no stage0 antigo; os novos tres
executaveis tem LC_UNIXTHREAD e nao dependem do dyld. A identidade
local de iPhone14,3 foi aceita, init chegou ao PID 1 e os 35 testes
passaram. /bin/df original produziu a tabela de md0, md1 e ramfs;
/bin/ps mostrou cabecalho mas retornou 1. Primeiro comando userland
real confirmado em QEMU, nao um boot completo. O proximo teste,
local-ios27-launchd-probe.sh, reutiliza o APFS principal, cria outra
imagem pequena com df, ps -ax e exec /sbin/launchd.darwin. Sem rede,
servicos adicionais, gravacao no telefone ou alteracao das imagens
anteriores. O avaliador distingue pedido de exec, libignition e marcador
de early boot; nao conta pedido de exec como inicializacao bem-sucedida.

O teste launchd-probe-Jh3uQvj0 confirmou /bin/df e /bin/ps -ax,
processos 1 e 5, libignition com hardware target d64ap e entrada no
launchd original (hello UUID, Darwin Bootstrapper Version 7.0.0).
O log mostra preboot lookup errno 25 e, depois, tarefas exclaves-boot
/fsck; fsck falhou por executavel requerido ausente, causando panic.
O panic reportou OS version 24B119, Hardware Model iPhone14,3.
local-ios27-fsck-probe.sh expande a imagem minima apenas com utilitarios
de armazenamento reais do rootfs/cryptex, preserva caminhos e links,
limita a expansao a 192 MiB antes da compressao e repete a transferencia
de PID 1. Nenhuma tarefa e substituida por um stub. Ainda nao executado
no WSL; preboot e demais dependencias permanecem em aberto.

O teste storage-apfs-Pmfkok7x acrescentou 30 arquivos reais (6402028
bytes antes da compressao), incluindo fsck, mount e suite APFS.
A imagem tem 532565 blocos de 4096 bytes. O launchd original executou
15 tarefas ate fips. O fsck real pulou a verificacao do container do OS
por nao reconhecer o ambiente como main/diagnostic OS; nao se afirma
que o container passou no fsck. Mount phases avancaram com avisos de
Data/Preboot ausentes, e fixup-mobile-tmp terminou. O bloqueio atual e
fips: required boot task executable not found. O script
local-ios27-fips-probe.sh inclui /usr/libexec/cc_fips_test da IPSW local
na copia experimental, sem trocar valores esperados de integridade ou
reescrever o cache existente. A execucao WSL ainda precisa ser validada.

No teste fips-apfs-YOw2OQAj o cc_fips_test original adaptado executou
22 testes de algoritmos com PASSED; o teste de integridade falhou
(fipspost_post_integrity -74), MAC calculado diferente do esperado,
result=false e FIPS_POST failed. Nao equivale a certificacao FIPS.
A proxima comparacao local-ios27-original-cache-probe.sh usa os 82
membros originais verificados por SHA-256, restaura arquivos selecionados
com bytes originais em uma nova arvore, conserva stage0 estatico e usa
QEMU CPU max. Nenhum MAC esperado e alterado. Pode falhar antes de
launchd porque o XNU atual foi preparado para cache sem PAC; esse e um
experimento para separar limitacoes da CPU/kernel da integridade do
cache. Nao representa teste do MT6897 fisico nem foi executado pelo
agente no WSL.

### Comparacao de CPU sem reconstruir o APFS original

O log original-cache-apfs-H27oVQjJ / qemu-resident-wlsvo8x5 confirma
82 membros de cache originais com SHA-256, 31 arquivos restaurados,
o APFS de 2183868416 bytes, 8 nucleos, montagem md0/md1, init (35/35)
e saida de /bin/df. Durante /bin/ps -ax ocorreu panic em vm_sanitize.c:643
na assercao ID_AA64MMFR2_EL1_VARANGE_MASK == 0. O PID 1 nao chegou ao
exec do launchd; portanto nao houve teste FIPS nessa rodada.

O QEMU max anuncia FEAT_LVA (VARANGE=1). O modelo neoverse-n2 do QEMU
9.2 anuncia PAC e VARANGE=0, assim como cortex-a710; ambos sao candidatos
para repetir a comparacao sem tocar na assercao XNU. Fonte: codigo QEMU
stable-9.2, target/arm/tcg/cpu64.c (modelos e registradores ID_AA64*).
Nao se presume que PAC esta habilitado no kernel ARM64 atual, nem que um
modelo virtual representa o MT6897 real.

O runner agora escolhe explicitamente neoverse-n2 ou cortex-a710 da lista
de CPUs instalada (auto-pac), nao cai silenciosamente em max/A76, grava
a versao e o modelo do QEMU e identifica o panic de VARANGE. Distingue a
execucao de df, tabela de ps e todos os comandos confirmados. Os testes
unitarios verificam esse comportamento. O proximo teste reutiliza a
imagem e o payload existentes, sem nova extracao ou recompilacao:

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
bash -n local-ios27-retry-original-cpu.sh
bash local-ios27-retry-original-cpu.sh \
  "$HOME/workspace/cybert-ios27-24B119/original-cache-apfs-H27oVQjJ" \
  "$HOME/workspace/cybert-ios27-24B119/launchd-probe-IzMz5t5M"
```

Caso o teste passe da assercao, avaliar na ordem: ps, exec do PID 1,
libignition, launchd, tarefas e resultado efetivo de FIPS. Caso falhe,
preservar serial.log e qemu-startup.log e diagnosticar o novo erro,
sem alterar o MAC esperado, o cache original ou remover a assercao.
Se desejar comparar A710 e N2 separadamente, o terceiro argumento do
script aceita o modelo explicito (quando disponivel). Nenhuma execucao
WSL nem teste no aparelho foi realizada pelo agente.

### Auditoria ARM64e e vinculo entre artefatos

Revisao independente em 31/12/2026: o arquivo local
loader/mt6897/build/ios27-offline/kernel.bin e o kernel dentro do
payload.bin desse mesmo diretorio possuem SHA-256
aaf7752dac0baf0c4b16402864b985c9403f48b46bdf76243e655af063a3acca,
18542928 bytes, CPU_TYPE_ARM64, subtipo 0, sem secao
__DATA,__pac_keys e sem LC_DYLD_CHAINED_FIXUPS. A CPU virtual pode
anunciar PAC sem que essa compilacao do XNU o use. A auditoria nao
comprova integridade criptografica ou PAC em execucao.

O novo inspect_ios27_kernel.py confere o Mach-O, valida comandos e
secoes, le o XNUP de forma estrita e distingue a presenca de metadados
PAC da verificacao em execucao. O runner passa a validar que o Stage1
contem exatamente o payload auditado, e salva os hashes do APFS, XNUP,
Stage1 e kernel em input-evidence.json; quando o QMP suporta expansao
da CPU, guarda tambem qemu-cpu-expansion.json. A antiga stage1.qemu
generica na raiz de build (13480 bytes) nao contem o payload offline;
nao deve ser usada no lugar do arquivo especifico do launchd-probe.
O teste de retry continua apontando ao diretorio especifico em WSL.

Inspecao local opcional (somente leitura):

```sh
python3 -B hakios-cybert/tools/inspect_ios27_kernel.py \
  hakios-cybert/loader/mt6897/build/ios27-offline/kernel.bin
python3 -B hakios-cybert/tools/inspect_ios27_kernel.py \
  "$HOME/workspace/cybert-ios27-24B119/launchd-probe-IzMz5t5M/payload.bin" --payload
```

O backend PAC arquitetural ja existe upstream em
arch/arm64/include/pexpert/BCM2837.h e arch/arm64/boot/src/pac.c;
HAS_APPLE_PAC e HAS_STD_PAC so sao habilitados quando __arm64e__ esta
definido. A configuracao LLVM atual (kernel/host/llvm/ld) passa
-no_fixup_chains e kernel/host/llvm/place-kernel.py rejeita chained
fixups. Nao se deve simplesmente mudar XNU_ARCH no ambiente atual:
kernel/build.sh remove BUILD/obj se a arquitetura/flags mudarem.
Uma futura prova ARM64e deve usar XNU_SRC e XNUDEPS separados e
validar um linker com o formato requerido pelo carregador antes de
qualquer tentativa de boot. O diagnostico do loader em
arch/arm64/boot/src/pac.c foi ajustado para nao imprimir palavras de
chave ou valores de ponteiros assinados. ROUNDTRIP-OK agora exige
assinatura diferente da entrada, strip e autenticacao corretos;
assinatura identica e inconclusiva. Essa mudanca afeta apenas o relato
diagnostico, nao o algoritmo PAC, e ainda precisa ser compilada e
validada em WSL. O loader binario anterior nao mudou.
Nao foi realizada compilacao ARM64e, alteracao de FIPS ou gravacao
no telefone. Os 32 testes Python de plataforma, serial e evidencias
passaram localmente; os novos recursos QMP precisam do WSL/QEMU real.

### Preflight de registradores da CPU e formato de fixups

Antes de repetir o teste de userland, e possivel executar um guest
ARM64 minimo (tools/qemu_cpu_id.S) que usa somente 128 MiB de RAM,
PL011 e registradores ID. Nao carrega XNU, IPSW ou APFS. O script
tools/qemu_cpu_id.py compila em uma pasta temporaria, executa por no
maximo 8 segundos por CPU em QEMU virt (sem rede), le CurrentEL,
MIDR_EL1, ID_AA64MMFR0_EL1, ID_AA64MMFR2_EL1, ID_AA64ISAR1_EL1 e
ID_AA64ISAR2_EL1. Registra VARange e APA/API/APA3 e diferencia recursos
anunciados da CPU de PAC funcional dentro do XNU. A saida requer um
quadro completo, sem registradores ausentes, truncados ou duplicados.
Os campos de bit seguem os manuais ARM (VARange [19:16], APA [7:4],
API [11:8], APA3 [15:12]). O teste nao prova que a CPU funciona com
todos os recursos do XNU/MT6897 fisico.

Comando opcional, antes do retry grande:

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
python3 -B hakios-cybert/tools/qemu_cpu_id.py --cpu auto-pac
```

Se `selected_compatible_candidate` indicar um modelo, pode-se usa-lo
como terceiro argumento de local-ios27-retry-original-cpu.sh. Esse
preflight e independente do retry anterior: se nao compilar ou nao
confirmar os registradores, guarde a mensagem e nao conclua que houve
uma falha do iOS. O assembly ainda nao foi compilado/executado localmente
(clang e QEMU nao estao disponiveis neste ambiente Windows; WSL requer
execucao pelo usuario).

Tambem foi ampliada a auditoria Mach-O para inspecionar os metadados
dos chained fixups: limites, versao, imports, formatos, entradas de
pagina e listas overflow, tamanho da secao __pac_keys e o formato 7
(CHAINED_PTR_ARM64E_KERNEL) que o loader atual entende. Isso permite
detectar um futuro artefato ARM64e com um formato incompativel antes
de inicializar. Nao valida nem assina cada ponteiro nem certifica PAC.
Os 41 testes Python locais (11 plataforma, 8 serial, 15 evidencias,
7 CPU ID) passaram; nenhuma imagem original, FIPS ou particao foi
modificada. O teste real no QEMU continua pendente.

### Resultado real Neoverse N2 e FIPS POST

O preflight do usuario em QEMU 8.2.2 confirmou VARange=0 e APA=5 em
neoverse-n2 e cortex-a710, selecionando N2. O retry com N2
qemu-resident-jhaaqcgd reutilizou o APFS original-cache-apfs-H27oVQjJ,
confirmou df/ps, a transferencia de PID 1, libignition e o launchd
original. O panic VARange anterior nao ocorreu. Foram observadas 18
tarefas distintas ate dirs_cleaner. O FIPS POST original relatou 23
testes PASSED, incluindo fipspost_post_integrity, all tests PASSED e
result=true. E evidencia de sucesso do POST em QEMU, nao certificacao
FIPS nem prova de PAC funcional (kernel ainda ARM64 comum). O fsck
pulou o container de OS, e Data/Preboot permanecem ausentes.

Novo bloqueio: dirs_cleaner - required boot task executable not found.
O script local-ios27-boot-task-probe.sh usa a copia anterior, localiza
o executavel original pela referencia de caminho do launchd ou nome
exato normalizado, adiciona apenas o arquivo verdadeiro e confere
SHA-256, sem reescrever qualquer Mach-O, cache ou teste FIPS. Reconfere
os 82 membros do cache original, launchd e cc_fips_test, cria novo APFS
e repete o boot com N2. Se nao encontrar o executavel real, termina
antes de reconstruir a imagem; nao cria stub/alias artificial.

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
bash local-ios27-boot-task-probe.sh \
  "$HOME/workspace/cybert-ios27-24B119/tree-6b2RxjtN" \
  "$HOME/workspace/cybert-ios27-24B119/original-cache-apfs-H27oVQjJ" \
  dirs_cleaner
```

Os testes de staging e evidencia serial passaram localmente; a
presenca/caminho do executavel de firmware deve ser confirmada em WSL.
Nenhum iOS completo ou gravacao em dispositivo foi realizada.

### dirs_cleaner executado e transicao para o cache de jobs

O teste boot-task-apfs-g9nYZcb2 / qemu-resident-3fm_hl8h incluiu o
executavel original /usr/libexec/dirs_cleaner (54256 bytes, SHA-256
b01aed7d2b940fb6020e0f5a460201622028aaa6c607112c540d56f3d3738409).
O processo dirs_cleaner[17] executou, launchd inicializou seu logging
como PID 1 e avancou a 28 tarefas distintas observadas. FIPS POST
repetiu os 23 testes aprovados, incluindo integridade e result=true.
As tarefas opcionais ausentes foram relatadas pelo launchd real;
nao se presume que todas as 28 tarefas executaram com sucesso.
Novo bloqueio: /System/Library/xpc/launchd.plist ausente e
launchd_cache_loader - required boot task executable not found.

O staging para launchd_cache_loader agora tambem copia o launchd.plist
original e sidecars de assinatura com os nomes originais, se presentes
na arvore extraida. Le o plist apenas para conferir sua estrutura e
contar registros; preserva os bytes e todas as configuracoes de
verificacao. Se a assinatura nao estiver no material extraido, informa
isso sem fabricar uma assinatura ou alterar parametros de seguranca.
O QEMU segue sem rede. Nenhum boot completo ou verificacao de
assinatura do cache foi confirmado nesta etapa. O teste seguinte:

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
bash local-ios27-boot-task-probe.sh \
  "$HOME/workspace/cybert-ios27-24B119/tree-6b2RxjtN" \
  "$HOME/workspace/cybert-ios27-24B119/boot-task-apfs-g9nYZcb2" \
  launchd_cache_loader
```

8 testes de staging e 16 de evidencias passaram localmente. O caminho
do executavel e a presenca dos sidecars reais precisam de confirmacao
no WSL. Nao iniciar servicos em rede nem gravar no aparelho.

### Limite estrutural: AMFI IOKit e cadeia de confianca

O teste boot-task-apfs-SIInhPYe / qemu-resident-px3v0hma adicionou
launchd_cache_loader (72288 bytes), launchd.plist (2535298 bytes,
732 registros) e launchd.plist.sig (20109 bytes), todos com bytes
originais. Os comandos df/ps e FIPS POST 23/23 passaram novamente.
O processo launchd_cache_loader[27] executou, encontrou o plist e
assinatura, porem abortou com `Unable to find AMFI` antes da
validacao da assinatura. Nao se trata mais de executavel ausente.

O log registra `Apple Mobile File Integrity (stand-in) (AMFI)`.
O codigo upstream kernel/overlay/bsd/kern/kern_minimac.c documenta
que o stand-in MAC nao e um mecanismo de seguranca e nao oferece o
servico IOKit AMFI. kernel/patches/0004-mach.patch omite o runtime
Image4/trust cache para BCM2837; kernel/patches/README.md tambem
documenta ausencia de carregamento de kexts. Logo, instalar amfid
sozinho nao resolve nem comprova a confianca exigida pelo loader.
Nenhuma verificacao foi desativada nesta rodada. Uma implementacao
legitima exige servico e verificacao real de assinatura/cadeia de
confianca, nao um stub que reporte sucesso. A viabilidade de portar
os componentes originais ao XNU aberto ainda nao foi demonstrada.

Inventario direto do ZIP IPSW local confirmou cinco membros com
extensao trustcache e kernelcache.release.iphone14. Isso comprova
apenas presenca de artefatos no archive, nao seu uso ou autenticidade.
O novo audit_ios27_security.py compara os tres artefatos do cache
com a origem, identifica indícios do envelope da assinatura, lista
candidatos AMFI/Image4 no rootfs e membros relevantes do IPSW.
Nao extrai kernelcache, nao carrega codigo e nao valida assinaturas.

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
python3 -B hakios-cybert/tools/audit_ios27_security.py \
  "$HOME/workspace/cybert-ios27-24B119/tree-6b2RxjtN/rootfs" \
  "$HOME/workspace/cybert-ios27-24B119/boot-task-apfs-SIInhPYe/image-tree" \
  'iPhone14,3_27.2_24B119_Restore.ipsw'
```

Os tres testes do auditor e 17 de evidencias passaram. O teste real
das arvores extraidas no WSL ainda esta pendente. A imagem experimental
nao deve ser instalada em hardware real nessa condicao.

### Auditoria WSL e inventario do kernel original

Em 01/01/2027, a auditoria WSL confirmou os tres arquivos identicos
ao rootfs (launchd_cache_loader, launchd.plist e launchd.plist.sig).
O plist tem 732 registros. A assinatura de 20109 bytes nao apresentou
sequencia DER externa completa, OID CMS SignedData nem marcadores IMG4
na checagem simples. Isso nao identifica seu formato nem sua validade.
O rootfs contem amfid (253968 bytes) e
System/Library/PrivateFrameworks/AppleMobileFileIntegrity.framework.
O daemon e o framework nao substituem automaticamente o servico IOKit
de kernel ausente no XNU atual.

O novo local-ios27-security-inventory.sh registra o cabecalho da
assinatura (indicios estruturais, nao verificacao), extrai o kernelcache
da IPSW local para pasta de evidencias exclusiva e usa `ipsw kernel
version` e `ipsw kernel kexts` para inventariar versao e nomes de KEXT.
Nao carrega nem instala KEXT. Os comandos seguem a documentacao do
blacktop/ipsw; sua execucao com a versao instalada ainda precisa ser
confirmada em WSL. Os 4 testes do auditor e 17 de evidencias passaram.

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
bash -n local-ios27-security-inventory.sh && \
bash local-ios27-security-inventory.sh \
  "$HOME/workspace/cybert-ios27-24B119/tree-6b2RxjtN" \
  'iPhone14,3_27.2_24B119_Restore.ipsw'
```

O objetivo e estabelecer o formato e a origem dos componentes de
seguranca para avaliar compatibilidade legitima. Nao confundir a
presenca de um KEXT na IPSW com portabilidade para o MT6897 ou com
um mecanismo de verificacao funcional. Nao modificar AMFI, trustcache,
assinaturas ou parametros de verificacao para simular sucesso.

### Superblob e retomada do inventario do kernel

O inventario WSL de 01/01/2027 confirmou que launchd.plist.sig inicia
com magic 0xfade0cc0 (Apple Code Signing embedded signature SuperBlob),
comprimento declarado 20109 bytes igual ao arquivo e quatro slots.
Nao e uma assinatura DER externa simples. Foi acrescentado um auditor
de superblobs e CodeDirectory (tools/inspect_ios27_job_signature.py),
com limites de slots, estruturas e hashes, e comparacao de paginas
para o layout contiguo suportado. Mesmo se os hashes coincidirem,
isso nao valida assinatura criptografica ou cadeia de confianca AMFI.

O ipsw extraiu corretamente kernelcache.release.iPhone14,3 em
security-inventory-XEA5YGdt/kernel/24B119__iPhone14,3. A busca anterior
era sensivel a maiusculas e nao localizou esse nome; corrigida para
-iname e argumento opcional de diretorio previamente extraido. Reusar:

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
bash -n local-ios27-security-inventory.sh && \
bash local-ios27-security-inventory.sh \
  "$HOME/workspace/cybert-ios27-24B119/tree-6b2RxjtN" \
  'iPhone14,3_27.2_24B119_Restore.ipsw' \
  "$HOME/workspace/cybert-ios27-24B119/security-inventory-XEA5YGdt/kernel"
```

Os 25 testes locais dos auditores e do avaliador serial passaram.
Ainda nao foi possivel confirmar os slots reais, os KEXTs ou a cadeia
de confianca no WSL. Nenhuma alteracao no firmware ou aparelho.

### Resultado do inventario WSL e comparacao de identidade

O inventario seguinte confirmou o kernelcache original Darwin 27.2.0,
XNU 13432.42.3~28 RELEASE_ARM64_T8110, e os nomes dos KEXTs
AppleMobileFileIntegrity, AppleImage4 e AppleSEP. Isso nao demonstra
compatibilidade com XNU 12377 adaptado ou com o SoC MT6897.
Os 619 hashes SHA-256 das paginas do launchd.plist original coincidiram
e cobrem o arquivo inteiro. O slot CMS tem somente cabecalho de 8 bytes;
nao foi verificada nenhuma assinatura ou cadeia de confianca.

O auditor `tools/audit_ios27_trustcache.py` compara CDHash e tipo de hash
por igualdade exata, sem carregar ou alterar trustcache. Leitura local
do IPSW confirmou cinco envelopes IM4P dos tipos trca, rtsc, trst e trcs,
com 34, 378, 3824, 132 e 371 registros respectivamente. Os tres testes
sinteticos do novo auditor e os oito dos dois auditores anteriores passaram.
O resultado de pertinencia do CodeDirectory verdadeiro depende do WSL:

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
python3 -B hakios-cybert/tools/audit_ios27_trustcache.py \
  'iPhone14,3_27.2_24B119_Restore.ipsw' \
  "$HOME/workspace/cybert-ios27-24B119/tree-6b2RxjtN/rootfs/System/Library/xpc/launchd.plist.sig" \
  "$HOME/workspace/cybert-ios27-24B119/tree-6b2RxjtN/rootfs/System/Library/xpc/launchd.plist"
```

Um registro encontrado nao prova cadeia de confianca, e uma ausencia
nao exclui mecanismos de confianca externos aos cinco arquivos. Nenhuma
mudanca no kernel, nas assinaturas, no firmware ou no aparelho.

### Evidencia WSL e revisao do repositorio publico (2027-01-01)

O resultado enviado pelo proprietario confirma que o CodeDirectory do
launchd.plist tem CDHash SHA-256 truncado
ae4f6a418d45f38d24eb40ae8bdbf50078037da1, tipo 2, cobertura integral e
hashes de paginas coincidentes. O registro apareceu exclusivamente no
trustcache trst de 141-09734-215.dmg.aea (versao 2, 3824 entradas).
Os cinco caches foram analisados; assinatura e cadeia de confianca
continuam nao verificadas. A incidencia dessa identidade no arquivo de
confianca e consistente com os artefatos de origem, mas nao constitui
autorizacao de execucao. O bloqueio observado permanece a dependencia
do servico de seguranca AMFI, e nao a falta desse CDHash no IPSW.

O GitHub main foi consultado na revisao 7d24c401f88684c4446fb7487fcbd11b27cef09d
(https://github.com/guilhermefelipeap/hakios-cybert/commit/7d24c401f88684c4446fb7487fcbd11b27cef09d).
O workflow off-device #55 terminou com sucesso
(https://github.com/guilhermefelipeap/hakios-cybert/actions/runs/53077359383).
Ele testa modelos, compilacao AArch64, fbdiag e handoff Stage1 com quatro
CPUs no QEMU virt; nao executa `make test-cybert` nem valida iOS original.
O README e STATUS publicados ainda descrevem fases iniciais, embora
o codigo Stage1, Goodix e Mali ja esteja presente no repositorio.

O checkout local tem HEAD 7482111, arquivos modificados e muitos novos
arquivos nao rastreados (incluindo uma copia aninhada do projeto). A
relacao de ancestralidade com main remoto nao foi verificada; nao fazer
pull, reset, add indiscriminado ou push antes de revisar os dois estados.
Os novos auditores e esta documentacao nao existem na arvore remota
inspecionada. Ausencia de LICENSE na raiz remota tambem merece revisao
das licencas dos componentes e dos upstreams antes de distribuir.

Os cinco testes Python locais selecionados somaram 36 casos aprovados
(trustcache, assinatura, inventario, evidencias QEMU e staging de tarefas).
Sao testes estruturais/fixtures, nao uma inicializacao real de iOS.
Prioridades: reconciliar o Git sem perder trabalho; integrar testes
off-device reproduziveis no CI sem arquivos Apple; avaliar a
compatibilidade ABI e seguranca do XNU 12377 com 13432 original; manter
flash e troca de slots suspensos conforme SLOT-RECOVERY-2026-12-31.md.
Nenhuma alteracao remota, acesso ao telefone ou flash realizado nesta revisao.

### Comparacao estrutural de kernels (proximo checkpoint)

O auditor somente leitura `tools/audit_ios27_kernel_abi.py` compara
cabecalhos Mach-O, LC_BUILD_VERSION, tipo de container, marcadores de
versao Darwin, nomes de segmentos e metadados dos componentes de
seguranca selecionados em LC_FILESET_ENTRY. Nao extrai componentes,
enderecos ou simbolos; nao carrega nem modifica codigo.

O arquivo local `loader/mt6897/build/ios27-offline/kernel.bin` foi
avaliado com sucesso: 18542928 bytes, ARM64 (subtipo 0), MH_EXECUTE,
platform 2, SDK e minimo 16.5.0, sem secao __pac_keys nem comando
LC_DYLD_CHAINED_FIXUPS, sem LC_FILESET_ENTRY, versao embutida
12377.121.6 DEVELOPMENT_ARM64_BCM2837. Esses sao metadados, nao prova
de compatibilidade ABI ou funcionamento de PAC. O pin de upstream do
projeto permanece xnu-12377.121.6; nao confirmamos uma publicacao
oficial de codigo-fonte correspondente ao stock xnu-13432.42.3~28.

Executar no WSL utilizando o kernel stock ja extraido:

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
python3 -B hakios-cybert/tools/audit_ios27_kernel_abi.py \
  "$HOME/workspace/cybert-ios27-24B119/security-inventory-XEA5YGdt/kernel/24B119__iPhone14,3/kernelcache.release.iPhone14,3" \
  'hakios-cybert/loader/mt6897/build/ios27-offline/kernel.bin'
```

Quatro testes novos do auditor, tres de trustcache e 17 de evidencias
QEMU passaram. O kernel stock verdadeiro ainda precisa ser avaliado
no WSL. Nao houve mudanca no kernel nem tentativa de flash, nem qualquer
alteracao de politica de seguranca.

### Resultado da comparacao e prova isolada de PAC (2027-01-01)

O resultado WSL confirmou o kernelcache original descomprimido de
67371008 bytes, ARM64e (subtipo 0xc0000002), MH_FILESET, 251 entradas,
chained fixups presentes, segmento __DATA_SPTM e kernel interno
com.apple.kernel com LC_BUILD_VERSION de iOS 27.2 para minimo e SDK.
AppleMobileFileIntegrity, AppleImage4 e quatro componentes SEP aparecem
como MH_KEXT_BUNDLE ARM64e. O kernel adaptado e MH_EXECUTE ARM64,
SDK 16.5, sem comando de chained fixups. O tamanho, os segmentos e
as versoes nao demonstram compatibilidade ABI. O codigo original e
especifico da plataforma T8110 e sua colecao nao e intercambiavel com
o kernel MT6897 simplesmente por carregar modulos ou copiar arquivos.

Foi acrescentada uma opcao `--standalone-pac` a tools/qemu_cpu_id.py.
O guest sintetico, exclusivamente QEMU virt, verifica o contexto EL1
sem MMU e a capacidade anunciada, assina um valor que nunca e acessado
como memoria, autentica apenas valores que criou e exige 16 roundtrips
corretos e representacoes distintas. Chaves sinteticas existem apenas
nesse guest descartavel. Sem XNU, IPSW, Android, rede ou armazenamento.
O campo standalone_pac_verified exige resultado completo e exit status 0;
runtime_pac_verified continua falso, pois nao testamos PAC no XNU.

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
python3 -B hakios-cybert/tools/qemu_cpu_id.py --cpu auto-pac --standalone-pac
```

Passaram nove testes de parser de CPU/PAC, quatro de auditoria de kernel
e 17 de evidencias do QEMU (30 casos). A compilacao AArch64 e a execucao
do guest sintetico dependem do toolchain e QEMU instalados no WSL e ainda
nao foram verificadas. Nenhum firmware, kernel ou aparelho foi modificado.

### PAC sintetico confirmado e preflight do toolchain ARM64e

O WSL do proprietario (QEMU 8.2.2) confirmou standalone_pac_verified
em neoverse-n2 e cortex-a710, ambos com APA=5, VARange=0 e status 0.
O candidato selecionado foi neoverse-n2. runtime_pac_verified permanece
false porque nao executamos XNU nem iOS nesse teste.

O upstream local `kernel/host/llvm/ld` usa -no_fixup_chains no caminho
de linkedição de kernel, e o build foi feito por padrao para ARM64.
Alterar XNU_ARCH no workspace atual pode eliminar BUILD/obj; ainda nao
fizemos essa alteracao. Primeiro, testar o compilador e o linker existentes
somente com C sintetico. O novo tools/probe_arm64e_toolchain.py testa
ARM64 controle, ARM64e direto e (opcional) o wrapper real com -mkernel,
inspeciona o subtipo Mach-O e as relocacoes autenticadas tipo 11. Faz
link apenas dos dois objetos diretos para um executavel de formato
de usuario com -fixup_chains e audita seus metadados. Nao executa
nenhum dos arquivos, nao usa a IPSW, e os arquivos temporarios nao sao
artefatos de boot. O link de kernel ainda nao foi verificado.

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
python3 -B hakios-cybert/tools/probe_arm64e_toolchain.py \
  --clang-dir /usr/lib/llvm-20/bin \
  --wrapper "$HOME/xnu-build/xnu-12377-hakios-deps/host/bin/xnu-clang"
```

Quatro novos testes do parser de relocacoes, quatro de kernel e nove
de CPU/PAC passaram localmente (17 casos). A compilacao Mach-O real e
link ainda precisam do WSL. Nenhum binario ou build existente foi alterado.

### LLVM 20.1.2: resultado real e correcao do preflight

O WSL confirmou compilacao e link ARM64 (chained fixups formato 2) e
compilacao ARM64e (subtipo 0x80000002), mas nenhuma relocacao autenticada
na primeira amostra. O ld64.lld 20.1.2 rejeitou explicitamente -fixup_chains
para arm64e. Nenhuma prova do linker de kernel formato 7 foi obtida.

O erro de xnu_clang_compat.h no wrapper foi causado pelo proprio auditor:
Path.resolve() seguiu o symlink para o upstream e o wrapper perdeu a
localizacao de XNUDEPS/host/bin. Foi corrigido para caminho absoluto sem
resolver o symlink, preservando a localizacao que o wrapper usa.
O auditor agora testa tambem uma funcao C sintetica com __ptrauth e flags
explicitas de PAC, separada das amostras anteriores. Busca somente linker
Mach-O ja instalado (THEOS, caminhos locais conhecidos e PATH), e aceita
--alternate-linker para um executavel local explicitamente escolhido.
Testa link de uma biblioteca sintetica alternativa somente se houver
objeto ARM64e com relocacao autenticada; nao baixa, instala ou executa
a biblioteca. Mesmo um sucesso nao confirma o link de um kernel.

Reexecutar o mesmo comando da secao anterior. Se o wrapper ainda falhar,
verificar a infraestrutura existente de dependencias sem editar arquivos
ou mudar flags de um build em uso. Se nao houver linker local apto, avaliar
uma ferramenta Mach-O de origem e versao verificadas em ambiente separado.
Seis casos de parser/paths do toolchain, nove casos CPU/PAC e quatro
casos ABI passaram (19). O novo teste real permanece a executar no WSL.

### Preflight corrigido e LLD upstream de novembro de 2026

O novo resultado WSL confirma wrapper ARM64e -mkernel compilado, sem
relocacao autenticada na primeira amostra; a amostra com __ptrauth
falhou no parsing de Clang 20 mesmo com flags, e nenhum linker
alternativo instalado foi detectado. Isso nao demonstra ausencia de
suporte a relocacoes no assembler. O preflight passa a testar o builtin
de constante autenticada separadamente e uma amostra assembly original
com @AUTH, formato documentado no LLVM 20.1.3:
https://llvm.googlesource.com/llvm-project/+/refs/tags/llvmorg-20.1.3/llvm/docs/PointerAuth.md

O commit oficial LLVM b1dc6f680e37cbb19b2ee5ee4195635229c4f6c3
(https://github.com/llvm/llvm-project/commit/b1dc6f680e37cbb19b2ee5ee4195635229c4f6c3)
de 03/11/2026 adiciona suporte a ARM64e autenticado no LLD Mach-O,
incluindo formatos de fixups de userland. O texto do commit registra
limitacoes para preload e stubs, logo nao garante formato de kernel 7.
Foi criado local-ios27-build-lld-pac.sh: verifica a relocacao sintetica
tipo 11 antes de baixar a revisao exata de fonte aberta, cria um diretorio
novo em HOME/workspace, compila somente LLD com dois jobs por padrao e
requer 20 GiB livres como margem operacional. Nenhum sudo, install,
mudanca do LLVM 20 ou do kernel existente. Ao terminar, compara o novo
linker com um objeto sintetico; nao executa a imagem nem testa XNU.

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
bash -n local-ios27-build-lld-pac.sh && bash local-ios27-build-lld-pac.sh --build
```

A etapa e opcional, requer rede para o GitHub e ferramentas de build
instaladas, e pode levar bastante tempo. Os 19 testes Python passaram;
Git Bash no ambiente Windows recusou a inicializacao por permissao,
portanto a sintaxe bash, compilacao real e a prova do linker novo
dependem do WSL. Nenhum download/build foi iniciado pelo agente.

### LLD 24 confirmado; candidato de linker de kernel

O log WSL de 01/01/2027 confirma CMake 3.28.3, Ninja 1.11.1,
compilacao LLD 2054/2054 e versao 24.0.0 na revisao fixada.
O builtin C, assembler e wrapper -mkernel com flags explicitas
produziram uma relocacao autenticada tipo 11 cada. O linker 20 rejeitou
esses objetos; o novo LLD produziu uma biblioteca ARM64e com chained
fixups formato 12, sem imports e uma pagina povoada. O novo binario esta
em HOME/workspace/cybert-lld-pac-dSVMsGsT/build/bin/ld64.lld.
O campo kernel_linker_verified permanece false: pac.c do loader aceita
apenas CHAINED_PTR_ARM64E_KERNEL (7). Formato 12 nao deve ser rotulado
como 7 nem tratado como intercambiavel.

O cctools-port (commit 0c93f85c942c8fa8ca52c41fbdd96a04634036af)
possui em cctools/ld64/src/ld/OutputFile.cpp, chainedPointerFormat(),
selecao explicita do formato 7 para ARM64e em modo kernel/kext.
https://github.com/tpoechtrager/cctools-port/blob/0c93f85c942c8fa8ca52c41fbdd96a04634036af/cctools/ld64/src/ld/OutputFile.cpp#L5658-L5682
Foi preparado outro build isolado com libdispatch e cctools fixados,
sem suporte TAPI/LTO/XAR nesta prova sintetica (nao e o toolchain final
do XNU). `local-ios27-build-cctools-probe.sh` compila em diretorio novo
no WSL e instala somente em prefixos privados da experiencia. O auditor
`tools/probe_kernel_linker.py` testa tres modos, exige MH_EXECUTE ARM64e
e metadados de cadeia formato 7 para a prova de fixture. Nao carrega
o kernel ou altera o loader; ate um sucesso nao e prova de boot.

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
bash -n local-ios27-build-cctools-probe.sh && bash local-ios27-build-cctools-probe.sh --build
```

Dois testes da nova prova, seis de toolchain e quatro ABI passaram (12).
O Bash/compilacao real do script requer WSL. Nenhum firmware, XNU ou
LLVM 24 existente foi alterado; nenhuma operacao no dispositivo.

### cctools formato 7 confirmado e build experimental ARM64e

O log WSL de 01/01/2027 do diretorio cybert-cctools-pac-QlVnry84
confirma que os dois modos kernel-static-pie e kernel-static geraram
MH_EXECUTE ARM64e, formato 7, zero imports, uma pagina povoada.
O kext sintetico tambem gerou formato 7, mas nao e executavel de kernel.
format7_fixture_confirmed=true; kernel_linker_verified=false e
kernel_boot_verified=false. Avisos de alinhamento da amostra e do
caminho /System/Library/Frameworks nao invalidaram o link; o fixture
passou a declarar alinhamento de 4 bytes explicitamente.

O script local-ios27-build-arm64e-xnu.sh passa da prova sintetica para
uma tentativa de compilacao real do XNU aberto, ARM64e, em uma copia
nova de fonte, upstream e SDK em HOME/workspace/cybert-xnu-arm64e-*. O
build original nao e usado como destino; BUILD e excluido da copia e
symlinks externos nas copias mutaveis fazem o script parar. Confira
o Git isolado, e use a infraestrutura antiga de ferramentas e fontes
somente como entradas. O cctools isolado e selecionado pelo caminho
THEOS privado e TOOLCHAIN=cctools. O processador e ARMv8.3-A com flags
PAC explicitas; nao removemos verificacoes ou criamos stubs novos.
O build da base ainda tem os stand-ins de seguranca documentados; isso
nao fornece seguranca real do iOS nem resolve AMFI. A toolchain pode
falhar por incompatibilidade de headers, flags ou linker, e o build
preserva logs e nao executa o kernel. Somente dois jobs por padrao;
nenhum download novo foi iniciado (dependencias existentes verificadas).

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
bash -n local-ios27-build-arm64e-xnu.sh && bash local-ios27-build-arm64e-xnu.sh --build
```

O primeiro checkpoint e a compilacao (ou primeira falha real) e a
inspecao de metadados do kernel se disponivel; nao e teste de boot.
O script precisa ser executado no WSL, nao foi testado neste Windows.

### Primeiro build ARM64e: qualificador nativo do compilador

O log da primeira tentativa (cybert-xnu-arm64e-Ufr0mEQZ, 01/01/2027)
mostra a falha primaria no header Mach port.h:238, com Clang 20.1.2
nao reconhecendo `__ptrauth` na declaracao de campo. Os erros seguintes
de tamanho de descritor (12 em vez de 16) e campos ausentes sao
consistentes com a falha de parsing. O hash do kernel ARM64 anterior
foi conferido intacto ao final. Nao alterar os layouts, retirar os
qualificadores ou desativar as verificacoes para contornar esse erro.

Na revisao LLVM ja baixada (b1dc6f680e37cbb19b2ee5ee4195635229c4f6c3),
o Clang possui o token __ptrauth, ParsePtrauthQualifier e o feature
ptrauth_qualifier. Isso e evidencia de fonte, nao de compilacao efetiva.
O script novo estende deliberadamente o build isolado LLVM existente
para `lld;clang`, reutilizando o cache e objetos do LLVM, sem baixar
ou instalar outro pacote. Preserva uma copia e hashes do LLD anterior.
O teste `probe_arm64e_qualifier.py` exige o recurso nativo, tamanho e
offset de uma estrutura sintetica, Mach-O ARM64e e relocacao tipo 11,
tanto no Clang direto quanto no wrapper -mkernel. Nao executa o objeto.

```sh
cd '/mnt/f/Downloads/Eu/Projeto HakiOS Cybert'
bash -n local-ios27-build-clang-pac.sh && bash local-ios27-build-clang-pac.sh --build
```

Somente se a prova passar, tentar novo build XNU isolado usando
`CLANG_DIR=$HOME/workspace/cybert-lld-pac-dSVMsGsT/build/bin`.
Nao reutilizar objetos do build Clang 20. Nenhum teste novo no telefone,
nenhuma prova de kernel funcional, PAC em XNU ou cadeia de confianca.

### XNU ARM64e compilado (01/01/2027)

Clang 24 passou nos dois fixtures de qualificador, com relocacao tipo
11 e asserts de layout, mantendo o LLD anterior intacto. O build limpo
cybert-xnu-arm64e-JWFJKCw3 chegou ao link cctools e gerou um kernel de
20547576 bytes, SHA256
895311456d31c56e67449d66860d04efa4b0d287fe1f37629bf3aae1d175cbeb.
ARM64e 0x80000002, __pac_keys 80 bytes, chained fixups formato 7,
394 paginas povoadas, zero imports. O cctools reportou assinatura de
desenvolvimento ficticia, que nao equivale a assinatura Apple. Hash
do kernel ARM64 anterior confirmado intacto. Sem prova de boot.

O proximo teste usa apenas esse XNU aberto adaptado e APFS diagnostico
ja existente, QEMU virt neoverse-n2 com um nucleo inicialmente. Preserva
inputs por hash e registra serial.log, qemu-startup.log e result.json.
Nao usa IPSW, nao conecta dispositivos ou rede. A prova de boot
diagnostico nao comprova PAC em runtime completo, AMFI ou iOS 27.2.
O script e local-ios27-qemu-arm64e-kernel.sh; executar com o caminho
do novo mach.development.bcm2837 como argumento.

### Primeiro boot ARM64e diagnostico confirmado

Log cybert-qemu-arm64e-kLYXJEnL: neoverse-n2, 1 CPU, loader reportou
32842 ponteiros assinados, 76987 relocados, zero pulados. Darwin
12377.121.6, BSD root md0, APFS diagnostico Root, SMP 1/1, launchd
do repositorio PID 1 e shell presentes; nenhum panic observado.
Timeout 124 ocorreu apos chegar ao shell; hashes dos inputs OK.
Nao e boot do iOS 27.2, nem prova independente de PAC runtime.
Proximo checkpoint: mesmo teste com CPUS=8, exigindo marcadores SMP
8/8 e processors 8. O script foi atualizado para registrar esses
campos e usar dois threads de compressor no caso multicore.

### ARM64e, 8 CPUs: boot confirmado, SMP nao confirmado

Log cybert-qemu-arm64e-oTyRR6ws: mesmos hashes, contagens do loader
32842/76987/0, PID 1 e shell presentes, sem panic. O banner informa
processors 8, mas dois marcadores CYBERT SMP STATUS: 1/8 (Ruuuuuuu)
contradizem a prontidao SMP. Nao classificar como 8/8. O ARM64 anterior
em logs/stage1-0oi1x2wy/serial.log reportava CPU_ON sucesso para CPUs
1..7, RUNNING OK, READY 8/8 e hw.activecpu 8. A causa da discrepancia
no ARM64e precisa ser diagnosticada a partir do serial completo e
fonte XNU da copia WSL. O script agora diferencia boot diagnostico de
prontidao SMP, imprime inclusive marcadores STATUS e eventos CPU_ON.

Diagnostico seguinte: no log ARM64e, CPU_ON retorna sucesso para
todos os IDs 1..7, entrada 0x50001240; todos ficam no estagio 1 por
5 segundos, sem registrar excecao, e AFFINITY_INFO=0. No header
psci_smp.h da fonte local, estagio 1 significa pedido aceito e 2
significa arm_init_cpu() em C. Nao e falta de reconhecimento PSCI.

Hipotese concreta no loader local: run.c publica secondary_cpu_entry
quando g_probe_keys_pa existe; othercore.c le other_cpu_start.probe_keys_pa
e psci_by_hvc. A inicializacao desses campos em othercore_start.c ocorre
em run_on_other_cpu(), que nao roda quando o kernel inicia no CPU0.
O QEMU usa HVC (platforms.h). Preparada uma variante isolada de loader
que inicializa e limpa o cache desses campos somente para qemu-virt,
mantendo PAC, fixups, kernel e loader original intactos. Teste primeiro
com 2 CPUs usando local-ios27-qemu-smp-loader-probe.sh KERNEL. A prova
local validou o patch de fonte e preservacao da original; compilacao
EFI e efeito sobre SMP ainda dependem do teste no WSL. Nao imprime
valores de chaves nem conecta ao telefone.

Resultado: variante cybert-qemu-smp-loader-IOw543RJ, loader.efi SHA256
c48038da6f934b23d015649314a25cab788152500fbd68de82c841aceca47fe2.
Log cybert-qemu-arm64e-YjkoPGQ4: CPU 1 passou pelos estagios 1, 2 e 3,
RUNNING OK, READY 2/2 (RR), PID 1 e shell, nenhum panic observado.
O kernel, APFS e loader original conferiram seus hashes; nenhuma
recompilacao do kernel foi necessaria. Resultado consistente com
hipotese do contexto secundario ausente. Proximo checkpoint: CPUS=8
com LOADER_EFI apontando para essa mesma variante, sem recompilar.
Ainda nao prova PAC runtime independente nem boot do iOS original.

### SMP ARM64e 8/8 confirmado

Log cybert-qemu-arm64e-ekHN6zch, mesmo kernel e loader candidato:
CPU_ON status 0 para 1..7, todos RUNNING OK e READY 8/8 (RRRRRRRR),
processors 8, APFS md0 e launchd diagnostico PID 1, sem panic.
Loader reportou 32842 assinados/76987 relocados/0 ignorados. Inputs
inalterados por SHA256. Nao substitui o loader original e nao prova
seguranca PAC em runtime independente nem o boot do IPSW completo.

Proximo checkpoint: repetir exatamente a imagem minima ja verificada
boot-task-apfs-SIInhPYe, com cache original, kernel ARM64e e loader
QEMU candidato; nao adicionar arquivos, nao contornar AMFI. O script
local-ios27-launchd-probe.sh agora aceita CYBERT_KERNEL e
CYBERT_LOADER_EFI, preserva hashes dos tres inputs e exige metadados
PAC e um modelo QEMU adequado para ARM64e. Verificar df/ps, FIPS POST,
launchd principal e eventual limite AMFI; nenhuma escrita no telefone.

### Primeira execucao userland original com XNU ARM64e (regressao)

Log launchd-probe-1eGZZCjN / qemu-resident-u_mhfqke: Stage1, janela
QEMU, RAM md0/md1, SMP 8/8, bootstrap PID 1 confirmados. Loader
reportou ROUNDTRIP-OK e KEYMEM mism=0 (autoteste do loader, nao prova
PAC em EL0). Bootstrap 35 checks, 2 falhas de shared mapping ramfs.
Os binarios originais df e ps -ax terminaram por sinal 11. O launchd
original entrou em libignition, encontrou d64ap, mas falhou no lookup
Preboot com 25, ignite retornou 25, PID 1 terminou e houve panic.
Nao chegou ao main do launchd nem ao POST FIPS ou AMFI desta vez.
O Preboot ausente ja existia na prova ARM64 anterior; a regressao
SIGSEGV deve ser investigada antes de assumir a causa. Os tres hashes
de entrada foram confirmados. O runner agora oferece --exception-trace
para repetir o mesmo payload sem reconstruir APFS, registrando apenas
eventos de excecao do QEMU (sem dump de registradores/chaves). Limite
de execucao e verificacao do tamanho do log a cada ciclo; resumo de
eventos relevantes preservado. A origem de cada sinal 11 ainda nao
foi confirmada, nenhum patch de seguranca ou arquivo Apple alterado.

Trace qemu-resident-foqn95qh: 3679867 bytes. A regressao foi reproduzida
e panic indica initproc failed to start (namespace 2 subcode 0xb).
Resumo contem multiplos Data Abort EL0->EL1, ESR 0x92000006/07/4f e
um FAR 0x601fc070c30 com ESR 0x92000004, seguido mais tarde de Undefined
Instruction EL1. A cauda sozinha nao determina falha de PAC nem PID
associado a cada evento. Novo auditor somente leitura
tools/audit_qemu_exception_trace.py classifica o log inteiro por ESR,
incluindo abortos de instrucao, classe/rotulo explicito PAC e FAR alto
como heuristica (nao afirmacao de endereco invalido). Sem novo boot.

Auditoria do trace completo: 15692 eventos, sem excecoes PAC explicitas;
3 abortos de dados EL0, ESR 0x92000004, mesmo FAR 0x601fc070c30 e
ELR 0x18e6bf170, em CPUs 2, 3 e 1. Repeticao indica falha de acesso
reprodutivel, nao atribui PID ou prova causa PAC. O auditor agora tambem
reconhece o rotulo QEMU Prefetch Abort (159 eventos no log fornecido).

Proximo checkpoint independente do dyld: fixture de diagnostico estatico
ARM64e el0_pac_fixture.S testa sign/auth IA, IB, DA e DB em EL0, com oito
modificadores e 128 chamadas getpid entre assinatura e autenticacao.
Exige mudanca observada de cada tipo e retorno correto, sem registrar
chaves. local-ios27-el0-pac-probe.sh compila a fixture sintetica com a
toolchain ja construida, valida que e Mach-O estatico sem dyld, integra
somente a copia do bootstrap APFS, roda a fixture e df/ps originais
sem exec de launchd. Nao modifica a imagem de sistema nem remove PAC.
Um sucesso separa a prova positiva de PAC basico em EL0 da falha de
ABI/dyld; nao prova compatibilidade completa com a Apple. 28 testes
host passaram; compilacao e execucao da fixture ainda nao verificadas.

### PAC sintetico em EL0 aprovado

Log cybert-el0-pac-rM4572WC / launchd-probe-bydG9rAu /
qemu-resident-guwxe1na: Mach-O ARM64e estatico compilado, fixture
EL0-PAC-PASS IA/IB/DA/DB sobre 128 getpid, bootstrap 35/35,
df/ps originais SIGSEGV novamente; sem panic (nao exec launchd).
Hashes de sistema, kernel e loader OK. Prova basica positiva de PAC
em EL0; nao prova que pager assina ponteiros do cache com as chaves,
discriminador e regime de enderecamento corretos. Patch upstream
0005-vm.patch mostra caminhos distintos vm_shared_region_slide_page_v5
e vm_dyld_pager signPointer/pmap_sign_user_ptr. Proximo passo e ler
a fonte efetivamente montada/compilada no WSL, nao supor que o patch
Windows corresponde a ela. Novo auditor somente leitura
tools/audit_ios27_dyld_pager.py captura definicoes e guards existentes.

Relatorio de 01/01/2027: os caminhos v5 e dyld pager estao presentes
e consultam pmap_sign_user_ptr, mas a primeira auditoria encontrou
somente a implementacao SPTM, que nao demonstra o caminho nao-SPTM
do nosso build. Foi ampliada a busca para headers inline e fontes C,
com identificacao de arquivos SPTM e opcao --focus. Inclui tambem o
estado JOP, a atualizacao do slide por task e configuracao de trace.
15 testes host de auditoria passaram, inclusive a regressao de header.
WSL retornou Wsl/E_ACCESSDENIED nesta sessao; o resultado da nova
auditoria na arvore compilada ainda depende da execucao pelo usuario.
Nenhuma correcao de runtime, imagem Apple ou particao foi aplicada.

Segundo relatorio: osfmk/arm/pmap/pmap.c contem o caminho nao-SPTM;
pmap_sign_user_ptr delega a pmap_sign_user_ptr_internal; arm_user_jop_disabled
retorna FALSE para ptrauth_calls. vm_shared_region_update_task armazena o
slide apos a insercao do submap. O relatorio nao inclui todo o corpo de
pmap_sign_user_ptr_internal nem fornece o slide efetivamente usado na
execucao. Por isso nao ha causa conclusiva do SIGSEGV. Novo auditor
tools/audit_ios27_cache_addresses.py verifica a geometria das tabelas de
mapeamento dos caches originais e procura enderecos em mapas estaticos;
sem --slide medido, a comparacao e explicitamente nao relocalizada.
17 testes host de auditoria passaram. Proxima analise combina o relatorio
de mapas com a fonte interna e o serial ja existente, sem novo boot.

Relatorio real: 83 arquivos de cache, 108 mapas; o sidecar .atlas nao tem
cabecalho dyld_v1 e nao foi interpretado como mapa. As tres linhas de
crash atribuem o mesmo PC 0x18e6bf170, FAR 0x601fc070c30, ESR 0x92000004
e slide 0xe2a4000 a df[4], ps[5] e launchd.darwin[1]. PC sem slide:
0x18041b170. A correspondencia anterior com .03 assumia slide zero e
nao identifica a instrucao real. O caminho pmap_sign_user_ptr_internal
desabilita interrupcoes, troca para chave JOP, chama assinatura IA/DA,
restaura estado e interrupcoes. Nenhuma falha de chave foi demonstrada.
O auditor agora correlaciona registros reais, deduplica replicas do
serial e le somente uma pequena janela de instrucoes do mapa executavel
correto, com llvm-mc opcional. 18 testes host passaram; o decode sobre
o cache real ainda nao foi executado nesta sessao. Sem novo boot ou flash.

Decode real: mapa executavel .01, offset 0x1b170, endereco original
0x18041b170. LLVM confirmou `ldr x8, [x19]`; o prologo inclui pacibsp,
mas imediatamente antes do acesso copia x0 para x19. A falha observada
e de traducao de dados ao dereferenciar o argumento; a instrucao em si
nao autentica ponteiro. O LR de df e launchd coincide em 0x18e6bf4a4;
o candidato a chamada e LR-4 = 0x18e6bf4a0. O LR de ps tem bits altos
diferentes e nao deve ser normalizado como se fosse prova. Novo suporte
a janela de tamanho configuravel, associacao de cada instrucao com seu
endereco quando LLVM decodifica todas, e alvo de BL imediato. 19 testes
host passaram. Proximo checkpoint: verificar o produtor de x0 antes
da chamada; ainda nao ha evidencia suficiente para modificar o pager.

Caller confirmado: BL em 0x18e6bf4a0 tem alvo 0x18e6bf140 (entrada da
rotina que falha). A segunda chamada carrega [x19], aplica a mascara
0x7fffffffff8 (campo de 43 bits com alinhamento de 8), chama helper
0x18e6b2624 e passa seu retorno em x0. O primeiro ramo tem AUTDA e
verificacao, mas nao e a chamada apontada pelo LR do crash. A hipotese
prioritaria e sobreposicao entre representacao de ponteiro do cache
e largura VA/PAC do kernel generico: a nota de pac.c cita TCR de um
build com T0SZ 26 (38 bits), ainda nao confirmado no runtime atual.
Fixture EL0 existente agora observa se os bits DA de um ponteiro
sintetico alteram o campo selecionado pela mascara; continua exigindo
AUTDA correto, nao usa o valor mascarado como endereco, nao imprime
ponteiros assinados ou chaves. O runner registra marcador de observacao
separado. 37 testes host passaram (19 auditoria + 18 runner). A fixture
nova ainda nao foi compilada/executada: WSL e Git Bash bloqueados neste
ambiente. Um resultado positivo sustenta incompatibilidade de geometria,
nao prova origem do ponteiro real e nao autoriza retirar autenticacao.

Log cybert-el0-pac-HiYr1Ecn / launchd-probe-ihbi7vEL /
qemu-resident-8yw74_sf: fixture compilada e executada, EL0-PAC-PASS
e EL0-PAC-LAYOUT: OVERLAP-OBSERVED (synthetic DA). SMP 8/8,
bootstrap 35/35, df/ps SIGSEGV, sem panic, hashes de entrada OK.
Isso demonstra sobreposicao no ponteiro sintetico mesmo com autenticacao
correta, nao prova que o campo de classe real tenha a mesma origem.
Novo auditor tools/audit_ios27_va_geometry.py inventaria T0SZ/TG0,
geometria de tabelas, limites VA e escritas TCR no XNU montado nao-SPTM.
O TCR citado no comentario de pac.c e apenas referencia de build, com
TG0 de 4 KiB, diferente do tamanho de pagina de 16 KiB reportado pelo
bootstrap; nao assumir que e a configuracao EL0 viva. Necessario
confirmar as definicoes efetivas antes de qualquer alteracao. 39 testes
host passaram (21 auditoria, 18 runner). Sem mudanca de TCR ou seguranca.

Relatorio VA enviado: quatro definicoes condicionais T0SZ_BOOT (25, 17,
26, 25); T1SZ_BOOT=T0SZ_BOOT na linha 1151; TCR_EL1_BASE incorpora
T0SZ_BOOT; pmap PGTABLE_ADDR_BITS usa 64-T0SZ_BOOT, o pmap troca TCR via
pta_tcr_value, e set_tcr contem uma verificacao de igualdade t0sz/t1sz.
Portanto nao e seguro alterar apenas T0SZ_BOOT: pode modificar o espaco
TTBR1 e invalidar PAC pre-assinado pelo loader (T1SZ=26), alem de alterar
geometria de tabelas e limites do pmap. O inventario anterior nao revelou
os guards que selecionam cada configuracao; modo --context agora produz
trechos completos e marcador de build para analisar uma variante isolada.
40 testes host passaram (22 auditoria + 18 runner). Nenhuma alteracao
de TCR, pmap, chaves, imagem iOS ou particao foi realizada neste passo.

Contexto exato: HAS_ARM_INDEPENDENT_TNSZ controla definicoes separadas
T1SZ_BOOT; sem ele T1SZ_BOOT=T0SZ_BOOT. O assert de igualdade em set_tcr
esta sob APPLE_ARM64_ARCH_FAMILY e DEBUG/DEVELOPMENT. O pmap de 4 KiB
calcula root_level=(T0SZ_BOOT-16)/9; o de 16 KiB usa nivel 1; constantes
globais arm64_root_pgtable_level/num_ttes dependem de T0SZ_BOOT. A troca
TCR por pmap fica sob __ARM_MIXED_PAGE_SIZE__. Portanto a variante
precisa auditar consumidores das constantes globais e flags efetivas,
nao suprimir asserts nem simplesmente mudar T0SZ. O teste independente
qemu_cpu_id.py --va-layout compara PACDA de ponteiros sinteticos em
TTBR0=38 e 43 bits, TTBR1 fixo em 38, granule TTBR0 de 16 KiB e TBI0.
MMU fica desligada; valida readback e AUTDA, nunca usa ponteiro mascarado
como endereco. Nao prova funcionamento de tabelas do XNU. 50 testes host
passaram (22 auditoria, 18 runner, 10 CPU ID); assembly ainda nao executado
no WSL. Nenhuma imagem original ou kernel de referencia modificado.

Resultado real QEMU 8.2.2 Neoverse-N2: VA38 OVERLAP, VA43 NO-OVERLAP,
roundtrip PAC passou, status 0. Isto confirma a comparacao sintetica
MMU-off e justifica estudar a geometria independente; nao confirma
que 43 bits funcionem com o pmap do XNU. O auditor agora le quatro
simbolos de constantes iniciais do Mach-O exato (gT0Sz/gT1Sz, nivel e
numero de entradas na raiz) e inventaria seus consumidores e macros
condicionais. 52 testes host passaram (24 auditoria, 18 runner, 10 CPU
ID). O arquivo compilado real ainda requer leitura no WSL; nenhuma
mudanca foi aplicada no kernel, loader, imagens ou particoes.

Mach-O de referencia confirmado SHA 895311...: gT0Sz=26, gT1Sz=26,
arm64_root_pgtable_level=1, arm64_root_pgtable_num_ttes=256 (4 KiB).
BCM2837.h define SUBPAGE_L1; suporte independente e definido em
apple_arm64_common.h, nao inferir sua ativacao no build generico. Para
43 bits com 4 KiB, TTBR0 precisa de raiz L0 (16 entradas), enquanto
TTBR1 de 38 bits permanece L1. Novo qemu_va_mmu.py/S testa isso com
tabelas reais 4 KiB num guest descartavel, alias identidade, alias
TTBR0 acima de 38 bits e alias TTBR1, escrita/leitura da mesma RAM e
roundtrips PACDA dos dois regimes. O guest nao carrega XNU ou imagens
de disco e nao altera o dispositivo. 61 testes host passaram (37 QEMU
e 24 auditoria). A montagem e execucao ARM64 no WSL ainda pendem;
isso valida apenas a topologia sintetica, nao o pmap real do XNU.

Resultado do guest MMU real: status 0, ALIASES OK, PAC BOTH OK;
VA43 NO-OVERLAP. Confirmadas as tabelas reais sinteticas e aliases,
mantendo T1SZ=26; nao equivale a um boot do XNU. Para editar o pmap
sem depender de novos recortes de log, foi criado export_va_source_review.py:
copia de revisao limitada de fontes relevantes do XNU montado, com
manifesto SHA-256 e hash do kernel de referencia, em diretorio novo
do projeto Windows. Nao copia o kernel, IPSW, .git ou dados do aparelho.
63 testes host passaram (37 QEMU, 24 auditoria, 2 export). A copia
real ainda precisa ser gerada no WSL, que nao esta acessivel diretamente
ao agente; nenhuma alteracao de runtime aplicada neste passo.

## Checkpoint VA43 / AMFI (2027-01-01, horario local)

- Kernel experimental isolado `cybert-xnu-arm64e-6lAhje11`, SHA-256
  `9df8223cdefa0aebbf0fe6f8176f091fb72e67434b7f2119e9e1036231f319ef`.
  Boot diagnostico confirmado no QEMU Neoverse-N2 com 1 e 8 CPUs.
- Fixture EL0: quatro roundtrips PAC em 128 chamadas, sem sobreposicao
  observada; df e ps originais executaram. Bootstrap 35/35.
- launchd original entrou em main como PID 1, 28 tarefas observadas,
  FIPS POST reportou sucesso. `launchd_cache_loader` abortou por ausencia
  do servico AMFI. Early boot nao completou; fsck pulou o container do OS.
- Inventario do kernel stock: 268 registros prelink, AMFI declara 13
  dependencias. A variante adaptada nao tem metadata prelink equivalente.
- O IPSW local apresenta 8/8 comparacoes de digest SHA-384 e 5 membros
  trustcache. Preflight dos artefatos launchd: 5/5 criterios locais e
  vinculo do cache estatico nas duas identidades; nenhuma autenticacao
  da cadeia Apple ou autorizacao de execucao demonstrada.
- A consulta enviada ao repositorio publico por tags `xnu-13432*` nao
  mostrou resultados no recorte fornecido; verificar status de saida
  para distinguir consulta vazia de erro de rede.
- Hardware: `tools/audit_cybert_android_readiness.py` coleta propriedades,
  features CPU declaradas pelo Android e MemTotal sem root ou escrita.
  Quatro testes host aprovados; nenhum aparelho conectado ao ADB nesta
  sessao. Isso nao mede janela RAM contigua nem confirma PAC/VA43 real.
- Sem flash ou troca de slot. A recuperacao do slot B continua nao
  comprovada. Nao usar contas ou dados pessoais no guest experimental.

Hardware real (Android em funcionamento): 8/8 registros de CPU com
`paca`/`pacg`; Android MemTotal 11703704 KiB e pagina de 4096 bytes.
MIDR/cluster lidos sem root: CPUs 0-3 cluster 0, 4-6 cluster 1 e CPU 7
cluster 2. Fixture `android_pac_probe.S` compilada ELF ARM64 estatico,
1888 bytes, SHA-256
`dc985311a1e3d86bd37fae6e0c4d1d2fe72ac95e9570c95cfb8e20737da3f94a`.
Execucao via adb/taskset (arquivo temporario, removido ao final) retornou
status 0 em todos os oito nucleos: PAC IA/IB/DA/DB validado na fixture,
SYNTHETIC MASK OVERLAP em todos. Nao confirma TCR EL1, VA43 ou XNU no
hardware. Novo `android_va_probe.S` observa mapeamentos anonimos isolados
em quatro enderecos, sem substituicao de mapeamentos e sem privilegios;
compilacao e execucao pendentes.

Fixture VA Android: bit32 e bit38 mapearam exatamente com leitura/escrita;
bit42 e bit43 foram rejeitados. CPU ID EL0 em oito CPUs: MMFR0
0x00000111ff000000, MMFR2 0x0000000100000000, ISAR1 0x0010101101211052.
APA=5 e VARange=0 na visao possivelmente sanitizada pelo Linux, nao
equivalencia total com o QEMU ou leitura privilegiada de EL1.

Auditoria de memoria DT vivo, sem root, executada com sucesso via ADB:
um banco anunciado de 12 GiB a partir de 0x40000000, 51 reservas fixas,
quatro nos de reserva dinamica, nenhum no desconhecido. A janela
nominal de alocacao EFI usada no telefone sobrepoe 22 reservas fixas;
PE EFI e XNUP sem sobreposicao fixa no inventario. O shim atual ja
recusa alocacao que cruza descritor reservado, e o parser recusa
reservas dinamicas nao resolvidas. Nao contornar essas guardas. O
cabecalho memreserve do FDT bruto e o handoff de LK nao foram medidos.
Sete testes host aprovados (auditoria viva e prontidao Android).

FDT bruto do Android, lido com autorizacao explicita via root em memoria
por `tools/audit_cybert_raw_fdt.py`: 502776 bytes, versao 17, zero entradas
no cabecalho memreserve, 51 registros fixos (abaixo do limite atual de
64), quatro nos dinamicos nao resolvidos. Confirmadas 22 sobreposicoes
fixas na janela EFI nominal; nenhuma em PE ou XNUP no inventario.
Cinco testes sinteticos do auditor aprovados. O arquivo bruto nao foi
gravado, e nenhum dado de bootargs foi emitido. O FDT do Android nao
prova o mapa de handoff LK nem disponibilidade fisica de RAM; manter
o bloqueio em mapa incompleto. Nenhum flash, reboot ou troca de slot.

Alocador EFI: `cybert_pool_find` busca o primeiro intervalo completo
de EFI_LOADER_DATA a partir do cursor, sem cruzar reservas, retroceder
ou exceder o pool/limite inclusivo de AllocateMaxAddress. Falha preserva
cursor e endereco; mapa vazio/incompleto continua bloqueado. Teste
portatil inclui 22 reservas sinteticas, limites e descritores invalidos;
compilado/executado no Windows com MSVC C11 /W4 /WX: aprovado.
Doze testes Python de auditoria de memoria/prontidao passaram e foram
integrados a test-cybert. Teste integral do shim (Clang/LTO) e regressao
QEMU pendentes no WSL, indisponivel nesta sessao. Nao altera o mapa de
reservas real nem estabelece prontidao de instalacao.

Regressao WSL enviada pelo usuario: `make test-cybert` completo passou
(incluindo shim Clang/LTO), seguido de `make test-stage1-xnu CPUS=8`,
log `stage1-jj4ekxnq`: EFI/XNU/APFS, ramfb 916x2034, touch e Home OK.
Aviso de ROM opcional vgabios-ramfb.bin ausente nao impediu o teste.
Auditoria DT vivo estendida, sem root: quatro requisicoes dinamicas
totalizam 169803776 bytes (~161,94 MiB) de tamanhos declarados, incluindo
1600 KiB cache de modem, 320 KiB nocache, 64 KiB protecao de codigo e
160 MiB CMA. Alinhamentos e alloc-ranges sao restricoes declaradas,
nao enderecos de alocacao efetivados. Duas novas provas sinteticas
adicionadas e auditoria no aparelho concluida. Mapa continua incompleto;
nao autoriza boot fisico. Proxima regressao especifica: mesma imagem
APFS iOS, mesmo kernel VA43 e mesmo EFI experimental no QEMU offline.

Regressao do userland iOS 27.2 enviada pelo usuario (QEMU offline,
`launchd-probe-aaNBpM36`, evidencia `qemu-resident-cjraapvv`): 8/8 CPUs
online, md0/md1 reconhecidos, APFS original reutilizado, df e ps -ax
com saida positiva, launchd original entrou em main como PID 1. FIPS
POST reportou 23 testes distintos aprovados, incluindo integridade
(nao certificacao). Mesmo bloqueio: launchd_cache_loader abortou por
ausencia de AMFI, seguido de panic; early boot nao confirmado. O
preboot nao foi encontrado e fsck pulou o container OS. O log informa
secure boot NO e AMFI/Sandbox stand-in; nao considerar cadeia de
confianca autenticada nem o ambiente equivalente ao iOS completo.
Hashes dos tres insumos (APFS, kernel VA43 e loader EFI) conferidos no
fim. Sem flash. Proximo marco: avaliar dependencias e disponibilidade
de componentes compativeis, sem simular autorizacao ou ignorar falhas.

Consulta oficial `git ls-remote --tags --refs ... 'refs/tags/xnu-13432*'`
retornou status 0 sem referencias: nenhuma tag correspondente foi
anunciada nessa consulta. Nao prova ausencia de codigo em todos os
ramos ou distribuicoes. O `SECURITY.md` da copia local do upstream
confirma que os substitutos AMFI/SEP nao implementam a cadeia segura
da Apple e que o chaveiro experimental nao e protegido. A migracao de
versao XNU, isoladamente, nao garante AMFI, SEP, SPTM ou compatibilidade.
Preservar a baseline QEMU e o bloqueio de instalacao. Inventariar fontes
oficiais e volumes/preboot separadamente, sem modificar assinaturas,
simular autorizacao ou usar dados pessoais no guest.

Listagem completa de tags oficiais enviada pelo usuario: maior versao
numerica `xnu-12377.121.6`, igual a base do kernel experimental; nenhuma
tag 13432 apareceu. Nao trocar a baseline por outra versao antiga.
Leitura local do ZIP IPSW (somente BuildManifest.plist): duas identidades
Customer Erase/Upgrade, 83 componentes cada, OS e Cryptex1 SystemOS/AppOS
com referencias de root_hash, metadata canonica do System e RestoreRamDisk
distinto por variante. Nenhum componente nomeado explicitamente Preboot
ou Data; isso nao prova ausencia dentro de imagens ou apos a restauracao.
Inspecionar a tabela de volumes do APFS experimental e do bootstrap com
o leitor somente leitura upstream `tools/apfs/apfs.py info IMAGE`;
nao criar volumes ficticios, selos ou cookies para forcar boot.

Inventario APFS enviado pelo usuario: System 533359 blocos de 4096
bytes, 146 arquivos, 47 diretorios, 69 links, zero snapshots; unico
volume com papel 0x0000, flag de selo nao presente. Bootstrap 1024
blocos, 6 arquivos, 6 diretorios, zero snapshots; unico volume tambem
com papel 0x0000. Cada consulta verificou 7 checksums sem erro, nao
todos os dados. Ausentes os papeis System (0x0001), Preboot (0x0010)
e Data (0x0040) no candidato, independentemente do nome do volume.
Criado `tools/audit_ios27_apfs_layout.py` para inventario de metadata
com o leitor upstream em stream somente leitura; auditoria de teste
no root.apfs diagnostico local passou, papel 0x0000 e 3 checksums
verificados. Quatro testes adicionados ao test-cybert. O auditor nao
reconhece nomes como papeis, nao considera flag de selo como prova de
assinatura, nao soma papeis de containers separados, nao aprova boot.

Auditoria repetida no WSL pelo usuario confirmou os mesmos papeis,
3 checksums de metadata sem erro por container e nenhum selo validado.
Revisao do unpack.sh: as imagens originais intermediarias sao removidas
depois de extrair os arquivos. Criado `local-ios27-original-volume-inventory.sh`
para reter exclusivamente a imagem OS do IPSW local, em pasta nova no
WSL e com 32 GiB livres, usando o fluxo AEA ja empregado pelo usuario
(pode consultar o servico de chaves Apple). Relatorio APFS somente
leitura; se o parser nao suportar DMG, guarda listagem 7z sem inferir
ausencia de volumes. Manifesto real revalidado localmente; execucao e
sintaxe Bash pendentes, pois WSL/Git Bash estao bloqueados neste host.
Nenhum arquivo do IPSW, imagem experimental, particao ou assinatura
foi alterado. O inventario original nao substitui AMFI nem validacao
de cadeia de confianca.

Inventario original enviado pelo usuario (`original-os-image-NwiR7yJw`):
2397696 blocos de 4096 bytes (9820962816 bytes), checkpoint xid 499,
um unico volume RaveB24B119.D64OS com papel System 0x0001, 228988
arquivos, 258559 diretorios, 2741 links, zero snapshots, sem flag sealed
mostrada pelo leitor. 13 checksums de metadata conferidos sem erro.
Correcao de interpretacao: o DMG OS de restauracao tambem nao contem
volumes Preboot/Data separados. A topologia de instalacao completa nao
pode ser inferida do DMG; nao tratar ausencia desses papeis isoladamente
como defeito do IPSW. Nenhuma verificacao de assinatura ou selo.
O container bruto excede teto residente teorico (7040 MiB), portanto
testar armazenamento separado no QEMU antes de tentar boot de userland.
O upstream tem virtio_blk somente leitura, /dev/rvblk0, ativado no QEMU
com virtio_blk=1. Criado `local-ios27-prepare-original-apfs.sh`: copia a
particao APFS do DMG para arquivo novo, verifica geometria/nome/papel
contra inventario e hash da fonte antes/depois. Novo modo opcional
READONLY_APFS em local-ios27-qemu-arm64e-kernel.sh: dispositivo QEMU
explicitamente readonly, raiz diagnostica md0 inalterada, console para
mount/leitura sem executar binarios da imagem. Sem modo opcional,
nenhum disco e o fluxo anterior permanece. Bash/execucao ainda pendentes
no WSL. Nenhuma escrita no Motorola ou na imagem de origem.

Execucao inicial da preparacao raw falhou: `dmg.py` recusou o arquivo
original com extensao .dmg por ausencia de trailer UDIF `koly`. O leitor
APFS anterior pode abrir containers raw diretamente, portanto a extensao
nao prova o formato. Corrigido: detector verifica NXSB/geometria ou
trailer UDIF, rejeita formato desconhecido. Caso raw, copia para pasta
nova e exige SHA-256 identico ao original; caso UDIF, usa extrator de
particao. Dois novos testes (raw com extensao .dmg, UDIF/ausencia de
magic) aprovados, total 6/6; detector tambem confirmou root.apfs local.
O formato efetivo do OS e a copia integral ainda precisam do novo teste
WSL. A tentativa anterior permanece intacta, sem alterar o DMG de origem.

Preparacao raw corrigida executada no WSL pelo usuario: origem raw-apfs,
`original-raw-apfs-e8bwZavE/original-system.apfs` com 9820962816 bytes,
papel System 0x0001 e SHA-256 identico ao DMG de origem. Inventario
confirmou 3 checksums de metadata sem erro, sem validacao integral ou
cadeia de confianca. A pedido do usuario, checkpoint publico publicado
no repositorio guilhermefelipeap/hakios-cybert, PR draft #2, branch
research/ios27-apfs-inventory-20270101, head 6f6ab86403efce1419a231c24f53bafd7a5f9402.
Somente auditor, 6 testes e nota sanitizada. Nenhuma imagem, binario,
log pessoal ou firmware enviado; main e outras mudancas locais intactas.
Proxima verificacao: leitura da copia raw com VirtIO explicitamente
readonly em QEMU, raiz diagnostica md0, sem executar binarios do volume.

Primeira tentativa QEMU com disco original readonly e serial stdio
(`cybert-qemu-arm64e-C6f9XPTd`) terminou por timeout 124 sem nenhuma
linha serial. Os quatro hashes de insumo conferiram. Nao confirma nem
falha especifica do kernel/driver, nem montagem ou boot: falta log de
startup. Separado modo de teste de descoberta (serial file, default)
do console interativo (opt-in READONLY_APFS_INTERACTIVE=1). Relatorio
agora distingue bytes serial, disco solicitado, discovery /dev/rvblk0
e capacidade do disco; se serial vazio, inclui ultimas linhas de
qemu-startup.log. Nenhum comando guest no modo de descoberta. Teste
WSL pendente antes de publicar o novo marco no GitHub.

2027-01-02: leitura QEMU readonly confirmada para SystemVersion.plist,
launchd e dyld originais, com 8/8 CPUs, sem panic, exit 0 e hashes
de entrada conferidos. PR #2 contem o marco e o probe validado.
Auditoria Mach-O posterior no WSL confirmou ARM64e 0x80000002 para
kernel adaptado e ambos executaveis. Kernel declara plataforma 2,
SDK/minimo 16.5; launchd/dyld declaram SDK/minimo 27.2. Isso e
metadado, nao prova por si so falta de ABI ou compatibilidade.
launchd declara 10 dependencias diretas (7 fortes, 3 weak), dyld
nao declara dylibs externas. Ambos tem chained fixups e intervalo
de assinatura; nenhuma assinatura autenticada. Novo auditor local
audit_ios27_cache_dependencies.py correlaciona essas dependencias
com o indice original do cache e com a identidade LC_ID_DYLIB
nos headers mapeados. Quatro testes sinteticos passaram; pendente
execucao real WSL. Nenhuma carga ou alteracao de executaveis.
Usuario pediu publicar apenas avancos relevantes, nao cada auditoria.

Auditoria de dependencias real: indice principal com 4767 imagens,
108 mappings, atlas ignorado por nao ter header de cache. As dez
dependencias diretas de launchd (sete fortes, tres weak) presentes,
LC_ID_DYLIB corresponde ao caminho e versao minima em todas. Isso
nao verifica dependencias transitivas, resolucao dinamica, ABI ou
autenticidade. Para reduzir repeticao de inventarios, novo modo
PROBE_RUNTIME_ABI=1 no runner readonly testa mmap PROT_READ/MAP_PRIVATE
dos dois arquivos originais, 128 mensagens Mach para o proprio processo
diagnostico, e trabalho de oito threads. Nada executado do volume OS.
Seis testes unitarios do probe passaram (quatro do auditor de cache
tambem). Novo modo QEMU pendente no WSL; sem publicacao intermediaria.

Resultado WSL cybert-qemu-arm64e-GUEQUDXH (2027-01-02): todos os
quatro diagnosticos runtime confirmados. mmap readonly launchd
639568 bytes e dyld 1446480 bytes: paginas e reads concordam. Mach
128 mensagens para a propria porta, 220671 ns cada. Threads: oito
em oito CPUs, 111 ms versus 511 ms com uma (medicao unica QEMU,
aproximadamente 4.6x, nao benchmark do telefone). SMP 8/8, sem panic,
status 0, hashes de entrada conferidos. Nao executou binarios do
volume OS, nao confirma compatibilidade integral nem autenticacao.
O bloqueio do boot original observado continua sendo AMFI/chain of
trust; repetir testes de CPU e leitura nao o resolve. Proxima
verificacao independente: census do diretorio APFS bruto original,
sem montar/escrever, para quantificar metadata efetivamente lida;
nao equivale a selo autenticado ou integridade de todos os dados.

Censo WSL original: 521072 entradas (258559 diretorios, 259772
entradas regulares, 2741 symlinks), 15316236538 bytes logicos
contados por entrada, decmpfs tipos 4 e 9. 58232 checksums de
metadata conferidos, zero ruins. Superblock registra 228988 arquivos;
diferenca de 30784 entradas regulares deve ser investigada por ID
de inode, nao interpretada como corrupcao ou hardlinks confirmados.
Novo auditor audit_ios27_apfs_inodes.py conta IDs unicos e repeticoes,
compara nlink dos IDs repetidos e evita ciclos de diretorio.
Quatro testes sinteticos e leitura do APFS diagnostico local passaram.
Original grande depende da execucao WSL. Nenhuma escrita ou
publicacao intermediaria.

Resultado original WSL: 228988 IDs regulares unicos, identicos ao
superbloco; 30784 referencias extras explicadas por 5615 IDs com
multiplicidade, todos nlink correspondentes, zero divergencias e
zero IDs multiplos ilegíveis. 40438 checksums de metadata nesta
passagem, zero invalidos, zero diretorios repetidos. Fecha a
discrepancia de contagem. Checkpoint consolidado de armazenamento,
runtime diagnostico e dependencias diretas publicado no PR #2,
commit 49b9213bcbc24fcd35fa9ae5723a2ad878d3166a, sem imagens ou logs
privados, sem merge. A base upstream SECURITY.md declara ausencia
de Apple SEP, enforcement completo de assinaturas e medidas de
boot; os stand-ins nao sao mecanismos de seguranca equivalentes.
O bloqueio AMFI do launchd original permanece; nao tratar novos
testes de armazenamento como uma solucao dele. Para boot equivalente
ao original, falta uma implementacao autorizada e autenticada,
compativel com a ABI e a plataforma, e a validacao no hardware.
