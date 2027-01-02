# Recuperação opcional de contato Goodix

O rastreador original permanece disponível em `cybert_goodix_event`.
Para integrações com relógio monotônico, inicialize
`goodix_timed_tracker` com zero e entregue os relatórios a
`cybert_goodix_timed_event`. Consulte `cybert_goodix_timeout`
periodicamente, inclusive quando não houver IRQ. Encaminhe o evento UP
ao consumidor quando a função retornar 1.

O prazo é fornecido pelo integrador em milissegundos. Após o prazo sem
relatório válido de toque, o rastreador emite UP uma vez e aguarda um
relatório vazio antes de aceitar outro contato. Relatórios corrompidos
e eventos de outros tipos não renovam o prazo. A subtração sem sinal
permite a passagem do contador de 32 bits pelo zero.

O prazo adequado depende da frequência real de relatórios do controlador.
O recurso ainda precisa de integração ao loop de IRQ e validação no sensor
físico. O teste de host é `make test-goodix-events`.
