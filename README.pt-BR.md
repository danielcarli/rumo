# rumo

![rumo](docs/screenshot.png)

O que falta fazer em cada projeto, para o [Omarchy](https://omarchy.org). Cada
repositório git em `~/Work` guarda as pendências no próprio `TODO.md`, commitado junto
com o código, e o rumo mostra todos lado a lado com o git e o GitHub Actions. Uma
**bússola na barra** fica com a bolinha verde quando não há nada aberto e amarela
enquanto algum projeto tem trabalho pendente.

[English](README.md)

- **Um arquivo por projeto**: checklists em Markdown (`- [ ]`) sob títulos `##`. O rumo
  só mexe nas linhas de checkbox; notas, blocos de código e links ficam como estão.
- **Git**: branch, commits para enviar ou puxar, alterações não commitadas, último commit.
- **CI**: a última execução do GitHub Actions de cada projeto, via `gh`. O switch
  **Acompanhar CI** desliga isso, e aí o rumo não consulta o GitHub.
- **Claude Code**: `C` abre um terminal no projeto com o Claude trabalhando no item
  selecionado. `rumo skill install` ensina o Claude Code a manter o `TODO.md` em dia.
- **Ao vivo**: edições feitas no editor ou por um agente aparecem na hora; desfazer nunca
  passa por cima delas.

Atalhos, comandos e build: veja o [README em inglês](README.md) ou aperte `?` na janela.
