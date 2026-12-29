# Fase 0 — Inventário Edge 60 Pro

Início: 2026-12-28 21:49 America/Fortaleza
Regra: nenhuma modificação no aparelho.

## Confirmado

- Aparelho: Motorola Edge 60 Pro
- Codinome: `cybert`
- SoC: MediaTek Dimensity 8350 Extreme / MT6897
- GPU: Mali-G615 MC6
- Árvore comunitária existente: LineageOS não oficial, com device tree e kernel publicados por Motorola-MT6897-Devs.
- Recuperação oficial: Motorola Software Fix no Windows identifica o aparelho e baixa firmware correspondente; resgate apaga os dados.
- Variantes conhecidas da família: XT2507-1, XT2507-2, XT2507-5 e XT2507-6. A variante exata importa para firmware, região e método de boot.

## Aguardando do aparelho

- [ ] Modelo exato XT2507-x
- [ ] RAM
- [ ] Armazenamento total e livre
- [ ] Versão do Android
- [ ] Patch de segurança
- [ ] Número da build
- [ ] Versão do kernel
- [ ] Canal/região do firmware, se aparecer na build
- [ ] Estado do bootloader, se já souber sem entrar em fastboot
- [ ] Backup completo verificável confirmado

## Como coletar sem modificar

Enviar prints de:

1. Configurações > Sobre o telefone
2. Configurações > Sobre o telefone > Informações do software
3. Configurações > Armazenamento

Não enviar IMEI, número de série ou número de telefone.

## Próximos passos depois dos prints

1. Identificar firmware stock exato da variante/build.
2. Confirmar caminho de recuperação no PC Windows.
3. Verificar compatibilidade conhecida de boot temporário/desbloqueio para variante + patch.
4. Só então decidir se a Fase 2 é viável neste aparelho.

## Recebido em 2026-12-28 21:52

- Armazenamento: 256 GB total, 147 GB usados, aproximadamente 109 GB livres
- Android: 17
- Patch de segurança: 2026-10-01
- Google Play system update: 2026-11-01
- Baseband: MT6897E_NR17.RC.MP.V18.6.6.P172.02.364R
- Kernel: 6.1.157-android14-11-g14047afecd8b-ab16012876
- Kernel build: #1 Tue Aug 4 11:44:32 UTC 2026

Ainda faltam: modelo exato XT2507-x, RAM, número da build/canal do firmware, estado do bootloader e confirmação de backup.

## Recebido em 2026-12-28 21:53

- Modelo/SKU: XT2507-1
- RAM física: 12 GB (+ 6 GB de otimização/RAM virtual)
- ROM: 256 GB
- Tela: 2712 x 1220
- Hardware: PVT
- NFC: sim
- Dual chip: sim

O número de série apareceu em um print, mas não foi registrado no inventário nem será publicado.

Ainda faltam: número da build/canal do firmware, estado do bootloader e confirmação de backup.

## Build confirmado em 2026-12-28 21:57

- Número da versão/build: A171VVH.36-27

Ainda faltam: canal/região do firmware, estado do bootloader e confirmação de backup.

## Fechamento do inventário em 2026-12-28 21:59

- Canal/região: RETBR
- Bootloader: bloqueado por enquanto
- Backup: the owner informou que já está no PC

Inventário da Fase 0 fechado. Recuperação oficial continua sendo Motorola Software Fix; antes de qualquer etapa invasiva, confirmar no PC que o backup abre e que o Software Fix reconhece o aparelho/firmware RETBR A171VVH.36-27.

## Update 2026-12-29

the owner confirmed Motorola Software Fix recognises the phone
("Ele reconhece", 2026-12-29 00:28 America/Fortaleza). Still to
confirm before any invasive step: that the PC backup actually opens,
and which exact firmware build Software Fix offers for this unit.

the owner also confirmed the PC backup opens (2026-12-29 00:29
America/Fortaleza). Recovery gate status: Software Fix recognises
the phone and backup opens; exact firmware build offered by
Software Fix still unrecorded. No invasive step authorised yet.

## Exact stock firmware on the PC (2026-12-29)

Motorola Software Fix downloaded the exact build running on
the phone, A171VVH.36-27 (fingerprint and modem version
match), into C:\ProgramData\RSA\Download\RomFiles on the
owner's PC. Present: lk.img, boot.img and vendor_boot.img
(64 MiB), dtbo.img, vbmeta.img, preloader.img, modem.img,
connsys and gpueb images, super in 54 sparse chunks.
Firmware stays local; nothing vendor is published.

## Bootloader unlocked (2026-12-29)

The owner unlocked the phone's bootloader himself on
2026-12-29 and confirmed it in chat. The unlock gate that
blocked the boot route is open. No partition has been
written by this project; recovery material (exact stock
firmware on the PC, backup) remains in place.
