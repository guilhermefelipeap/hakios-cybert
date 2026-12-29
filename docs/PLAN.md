# Plano bare-metal HakiOS — Motorola Edge 60 Pro

Data: 2026-12-28
Decisão de Guilherme: seguir a rota bare-metal com HakiOS.
Estado: nenhuma modificação autorizada ou feita no aparelho.

## Objetivo

Ligar o Edge 60 Pro, escolher Android ou iOS e, ao escolher iOS, executar XNU/Darwin diretamente no hardware, sem kernel Linux/Android por baixo durante a sessão.

## Base técnica escolhida

- Núcleo: HakiOS (`oosexgang/hakios-xnu-kernel`) como referência principal de XNU, loader, drivers e Metal.
- Referências MediaTek: ports comunitários MT6878/malachite, MT6877/ruby, MT6785/begonia e MT6768.
- Referência Mali: Scion e PanVK/Panthor, sem assumir compatibilidade direta com Mali-G615.
- Fonte de hardware: device tree vivo do aparelho, firmware stock exato e árvore MT6897 pública de outro fabricante apenas como referência de SoC.

## Bloqueios conhecidos

1. HakiOS upstream é focado em Qualcomm/Adreno; Edge 60 Pro é MediaTek MT6897 + Mali-G615.
2. Motorola MediaTek normalmente não oferece desbloqueio oficial simples; relatos atuais apontam exploit Val Protocol para XT2507-1, dependente de variante/patch e com risco.
3. Não há UEFI Mu-Silicium pronta conhecida para `cybert`/MT6897.
4. Não há driver Metal pronto conhecido para Mali-G615 neste ecossistema.
5. Apple ID, iCloud, App Store e iMessage não são objetivo dos projetos-base.

## Fases e critérios de avanço

### Fase 0 — Inventário e recuperação, sem modificar

Coletar: variante XT2507-x, RAM/armazenamento, build Android, patch, kernel, espaço livre, estado do bootloader, firmware stock exato, método de recuperação e backup verificável.

Parar se: não houver firmware/recuperação confiável, backup incompleto ou variante incompatível com qualquer método conhecido de boot temporário.

### Fase 1 — Reproduzir a base fora do celular

- Clonar HakiOS e referências MediaTek em workspace próprio.
- Compilar kernel aberto e rodar em QEMU.
- Mapear o que é comum, o que é Qualcomm e o que precisa de camada MT6897.
- Criar repositório do port `cybert` sem arquivos Apple/vendor.

Critério: build reproduzível e QEMU chegando ao ponto documentado pelo projeto.

### Fase 2 — Boot temporário em RAM

- Confirmar desbloqueio/boot temporário para a variante e patch exatos.
- Portar UEFI/loader mínimo ou chainloader a partir do LK.
- Primeiro payload apenas diagnóstico: CPU, EL, memória, framebuffer, logs e retorno seguro.
- Nada gravado em partição nesta fase.

Critério: payload sobe repetidamente, registra log e reboot volta ao Android sem alteração persistente.

### Fase 3 — XNU mínimo

- Descrição MT6897/cybert: GIC, timers, PSCI/SMP, memória, framebuffer do bootloader.
- Um núcleo primeiro, depois oito núcleos.
- Rootfs em RAM; launchd/SpringBoard por renderização de software.

Critério: tela inicial estável por 30 minutos, sem aquecimento severo e com retorno limpo.

### Fase 4 — Entrada e energia

- Touch, botões, brilho, bateria, RTC, thermal, cpufreq e suspensão.
- Watchdog e saída de emergência por combinação física.

Critério: uso básico repetível por 1 hora e retorno garantido.

### Fase 5 — Armazenamento e dual boot

- Driver UFS somente leitura primeiro.
- Partição própria `darwin`, com escrita limitada por GPT.
- Seletor Android/iOS no boot e recuperação documentada.
- Dados iOS persistentes separados do Android.

Critério: dual boot repetível, Android intacto e recuperação testada.

### Fase 6 — GPU/Metal Mali-G615

- Bring-up da GPU: clocks, power, SMMU, firmware, filas CSF e memória.
- Ponte Metal usando lições de Scion/PanVK.
- Liquid Glass e aceleração da interface.

Critério: sessões de 1 hora sem crash gráfico, temperatura controlada.

### Fase 7 — Hardware restante

Wi-Fi, Bluetooth, áudio, sensores, câmera, modem/chamadas, NFC, biometria e acessórios, cada um como subprojeto com critério próprio.

## Regras de segurança do projeto

- Não desbloquear bootloader, fazer root ou gravar partição sem autorização específica de Guilherme para aquela etapa.
- Não usar exploit sem antes confirmar variante, patch, firmware de recuperação e backup.
- Não redistribuir IPSW, firmware Apple ou arquivos vendor.
- Cada avanço precisa de log/prova; “compilou” não conta como “funcionou no aparelho”.
