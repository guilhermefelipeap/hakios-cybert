# Pesquisa de boot Cybert

O teste do usuário retornou "command is not implemented!" após download
do arquivo. O slot A iniciou o Android A171VVH.36-27 posteriormente.
Não há confirmação da execução do diagnóstico nesse teste.

- Protocolo AOSP: https://android.googlesource.com/platform/system/core/+/a057057/fastboot/fastboot_protocol.txt
  separa download, boot e flash.
- AOSP A/B: https://source.android.com/docs/core/ota/ab/ab_implement
  descreve slots e variáveis de estado. O comportamento específico do
  Motorola deve ser verificado no aparelho.
- https://github.com/otti83/hackiOS-TB375FC-pub relata boot do XNU no
  Lenovo TB375FC com substituição de boot_a. É outra placa e outra cadeia
  de recuperação. O procedimento não foi validado no Cybert por esta pesquisa.

A pesquisa não encontrou uma rota RAM-only publicamente validada para
esta build do XT2507-1. O slot A está ativo segundo a última consulta
fornecida pelo proprietário. Não presumir que o slot B esteja íntegro.
O firmware local e seus hashes não provam o conteúdo instalado.
