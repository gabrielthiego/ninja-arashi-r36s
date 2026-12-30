# Ninja Arashi 1, 2 e 3 — port para R36S

Port em andamento para o R36S (dArkOS), feito por **Gabriel Thiego e Gaia**.

> Este repositório **não contém arquivos do jogo** (sem APK, OBB, dados, texturas ou som).
> Use a sua cópia legal do jogo. Aqui ficam só técnica, estado e ferramentas do port.

## Estado (2026-12-30)

- **Motor/origem:** Unity IL2CPP arm64 (Android)
- **Estado:** Jogável no 3 com controle por quadradinho; 1 e 2 com o mesmo mapa aplicado, aguardando prova
- **Próximo passo:** Prova botão por botão no 1 e no 2 e disposição fina dos botões.

## Técnica

Técnica do quadradinho: botão físico vira toque no retângulo real do botão da tela, contato mantido enquanto segurado. Select só mostra/esconde a seta; alavanca esquerda é o personagem, direita move a seta, L3 clica. Inspirado no retângulo de toque do FIFA 14 do Riosporteador124.

## Padrão da dupla

- Controle completo botão por botão; exceção só documentada na ficha do jogo.
- Jogo touch sem gamepad: técnica do quadradinho (botão físico = toque no retângulo real do botão da tela).
- Select mostra/esconde a seta sem matar os botões; alavanca esquerda é o personagem.
- Desempenho: primeiro o grosso (memória/CPU), depois detalhes, por último perfume.
  Textura menor, som pré-carregado fora e o que ocupar memória sai primeiro;
  quebrou alguma coisa, volta um por vez com backup nomeado.
- Sonda em todo jogo: quadros, memória, botões e erro exato no log.
- Trava de loja/licença não se quebra nem se falsifica.

## Créditos

- Port: **Gabriel Thiego e Gaia**
- Técnicas de referência da comunidade R36S, creditadas em cada ficha quando usadas
  (ex.: Riosporteador124/Dani, Bruno Alves).
- Ninja Arashi 1, 2 e 3 pertence aos seus respectivos detentores de direitos.

## De onde veio o conhecimento

- Quadradinho: ideia do Gabriel, técnica de toque no retângulo real de referência do Dani (FIFA 14) e estado segurado (Teslagrad); implementação da dupla provada no Arashi 3.
- Referências gerais: Riosporteador124 (Dani), Bruno Alves (log/atualização e ports de 2 GB), PortVerse (comunidade) e NextOS (ports de referência), creditados quando usados; o resto é estudo/trabalho próprio da dupla.
