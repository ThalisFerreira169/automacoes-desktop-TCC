
# Projeto TCC — Ferramenta de Automação Desktop
Este é um software feito para automação de testes em ambientes Desktop feito na linguagem C. Software feito como parte do Trabalho de Conclusão de Curso (TCC) de Thalis Ferreira.

## Sumário
- [Estrutura do repositório](#estrutura-do-repositório)
- [Como compilar o projeto](#como-compilar-o-projeto)
- [Como executar o projeto](#como-executar-o-projeto)
- [Uso (passo a passo)](#uso-passo-a-passo)
- [Arquitetura / arquivos principais](#arquitetura--arquivos-principais)
- [Autor](#autor)

---
## Estrutura do repositório
```

/
├─ gui/
│  └─ main.c            # Interface gráfica principal
├─ core/
│  ├─ automation.c      # Lógica das ações e executor
│  ├─ automation.h
│  ├─ mouseActions.c    # Funções de clique e movimento do mouse
│  ├─ mouseActions.h
│  ├─ typeText.c        # Funções de digitação
│  └─ typeText.h
├─ Makefile
└─ README.md

````

---

## Como compilar o projeto

### Usando o Makefile (recomendado)
Abra o terminal **MinGW/MSYS2** na pasta do projeto e execute:
```bash
make
````

Será gerado o binário:

```
AutomationTool.exe
```

### Compilação manual via GCC

```bash
gcc core/automation.c core/mouseActions.c core/typeText.c gui/main.c -o AutomationTool.exe -municode -Wall -lcomctl32 -lgdi32 -luser32
```

---

## Como executar o projeto

Após a compilação, execute o programa normalmente:

```bash
AutomationTool.exe
```

---

## Uso (passo a passo)

1. **Abra o programa.**
2. Clique em **Adicionar**.
3. Escolha o tipo de ação:
   * **Mouse:** Após clicar em OK, clique na tela no local desejado.
     Em seguida, defina o tempo de atraso (em milissegundos).
   * **Teclado:** Insira o texto que será digitado e defina o tempo de atraso.
4. A lista exibirá todas as ações registradas, mostrando tipo, conteúdo e delay.
5. Use **Subir** / **Descer** para reordenar as ações.
6. Use **Excluir** para remover uma ação.
7. Clique em **Executar** e defina o número de repetições da automação.

---

## Arquitetura / arquivos principais

| Arquivo               | Função                                                                   |
| --------------------- | ------------------------------------------------------------------------ |
| `gui/main.c`          | Interface Win32 e controle de janelas e diálogos.                        |
| `core/automation.c`   | Lógica principal: lista de ações e execução sequencial.                  |
| `core/mouseActions.c` | Implementa `clickMouse`, `rightClickMouse`, `moveMouse` com `SendInput`. |
| `core/typeText.c`     | Converte texto ANSI → wide e envia teclas com `SendInput`.               |
| `Makefile`            | Script de compilação automática do projeto.                              |

---

## Autor

Desenvolvido por **Thalis Ferreira**
Ano: 2025
Projeto de Trabalho de Conclusão de Curso (TCC) em Sistemas de Informação
