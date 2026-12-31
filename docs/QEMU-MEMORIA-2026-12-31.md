# Cybert em 31/12/2026 — memória e userspace

Ubuntu 24.04.5 no WSL2, 11 GiB de RAM visíveis, cerca de 10 GiB disponíveis
no início, QEMU 8.2.2 AArch64 TCG, Clang e LLD 20. Referência de arquitetura
[Shennong](https://github.com/nokichh/hakios-shennong). O documento remoto
docs/IOS27.md não ficou acessível. Foram mantidos os drivers MT6897 e Mali.
Sem acesso ao celular, flash, alteração de watchdog, IPSW ou imagens existentes.

## Testes na raiz do repositório hakios-cybert

```bash
python3 -B tools/test_cybert_ios27.py
python3 -B tools/teste_qemu.py --smp
python3 -B tools/teste_qemu.py --memory
python3 -B tools/teste_qemu.py --userspace
tmp=$(mktemp -d)
clang-20 -O2 -flto -fuse-ld=lld-20 -Wall -Wextra -Werror tools/test_shim_memory.c -o "$tmp/test-shim"
"$tmp/test-shim"
clang-20 --target=aarch64-none-elf -ffreestanding -nostdlib -fno-builtin -fno-stack-protector -mgeneral-regs-only -mstrict-align -fpie -fvisibility=hidden -O2 -Wall -Wextra -Werror -c loader/mt6897/uefi_shim.c -o "$tmp/shim.o"
```

Seis testes Python passaram. No Linux o teste usa QEMU_SERIAL_FIFO=1
no script vizinho ../upstream/hakios-xnu-kernel/tools/qemu-kernel.sh.
O modo usa stdin por FIFO, sem monitor, e ESP virtual somente leitura.
O modo original continua disponível com QEMU_SERIAL_FIFO=0. As tentativas
qemu-7zyu0y71, qemu-tn72ymhd e qemu-t2khkyya em logs/ pararam antes do
boot por bloqueio de socket Unix e de escrita em /var/tmp.

## Resultados em QEMU virt

Darwin 12377.121.6 e APFS Root em md0. Cada linha reúne dois boots de
1 CPU em logs/qemu-s_hyq3w6. A janela começa em 0xf4000000 com status 0.
O limite é vm_compression_limit=131072. A coluna do compressor indica
a extensão virtual em MiB inteiros, sem medir consumo físico ou desempenho.

| QEMU | Janela MiB | hw.memsize em bytes | launchd MiB | Compressor padrão / limitado MiB |
|---|---:|---:|---:|---:|
| 5G | 2176 | 2280652800 | 2175 | 2175 / 2048 |
| 6G controle | 3200 | 3354394624 | 3199 | 3199 / 2048 |
| 8G | 5248 | 5501878272 | 5247 | 5247 / 2048 |

O controle reproduziu logs/qemu-m1m79xs7. Em todos os pares hw.memsize
ficou 1 MiB abaixo da janela e permaneceu igual ao variar o limite.
A primeira análise retornou erro porque o rótulo 5G não correspondia
ao padrão em M. O analisador passou a subtrair os endereços da região.
O resumo inicial foi preservado. A reavaliação dos seis boots passou
em logs/qemu-s_hyq3w6/reavaliacao.txt, com repetição de 8G sem limite
em logs/qemu-userspace-ErxNr1.

Em logs/qemu-6sbbs9bo, 6G com limite, hw.ncpu e hw.activecpu confirmaram
2, 4 e 8 CPUs, com 3199 MiB e compressor de 2048 MiB, como em
logs/qemu-9m2b5xlp. O aviso de afinidade de vm_pageout_iothread_internal
com o conjunto de processadores já ocorria antes e continua pendente.
Nenhum panic nos 11 boots completos.

Em 8G sem limite e 6G com limite (logs/qemu-bw8i5k_d), páginas de 16384
bytes, mmap de /sbin/launchd coerente com leitura, cópia privada após fork
e 16 KiB compartilhados por shm passaram. ps confirmou launchd PID 1
antes e depois. Trata-se do launchd de diagnóstico do projeto.
A interface gráfica e os serviços reais do iOS 27.2 continuam sem validação.

## Mini-UEFI MT6897

O mapa anterior anunciava como livre parte do alocador do stage1
[0x58000000, 0x90000000) no perfil do telefone. AllocateAddress só
verificava alinhamento. O novo mapa separa o alocador, XNUP, framebuffer,
pstore e uma janela XNU por vez. A solicitação precisa caber em um único
descritor livre. Foram testados limites, estouro, sobreposição, nova
solicitação, liberação e ordem das reservas no host. A compilação do objeto
AArch64 passou. O QEMU virt usa outro firmware e não executou este shim.

O modelo ainda depende do banco de DRAM e das reservas informadas pelo
handoff. Antes de qualquer conclusão sobre capacidade física, conferir
todas as regiões reservadas do DT da placa e testar a integração stage1
com o loader em ambiente emulado. Nenhum endereço foi forçado nos boots.
