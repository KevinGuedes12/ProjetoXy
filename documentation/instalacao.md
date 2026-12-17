# Instalação do Projeto XY no Windows x64

## Para jogar

1. Entre no GitHub com uma conta autorizada e abra a [versão 0.15.3](https://github.com/KevinGuedes12/ProjetoXy/releases/tag/v0.15.3).
2. Em **Assets**, baixe **ProjetoXY-0.15.3-Windows-x64.exe**. O arquivo inclui o jogo, Godot 4.8 estável, a extensão C++ e a biblioteca de threads. SQLite e Zstandard estão ligados à extensão.
3. Abra o instalador, selecione **Instalar** e depois **Abrir Projeto XY**. A partir daí, use **Projeto XY 0.15.3** no menu Iniciar.

O instalador funciona sem internet, Git, Python ou CLion. Use Windows x64 com .NET Framework 4.8 e vídeo compatível com o modo OpenGL do Godot. O pacote utiliza a distribuição oficial do Godot em modo de jogo. A versão 0.15.3 do instalador não tem assinatura digital. Para conferir a integridade, compare o resultado abaixo com o arquivo **.sha256** publicado na mesma versão.

```powershell
Get-FileHash -Algorithm SHA256 .\ProjetoXY-0.15.3-Windows-x64.exe
```

A pasta de instalação é `%LOCALAPPDATA%\Programs\ProjetoXY\0.15.3`. O instalador verifica o conteúdo antes de gravar, aceita uma instalação idêntica e interrompe se detectar arquivos diferentes na pasta de destino. A opção `--extrair "C:\Jogos\ProjetoXY"` extrai para uma pasta nova, sem atalho. Execute **ProjetoXY.exe** na pasta extraída.

Os universos ficam no diretório de dados do Godot, normalmente `%APPDATA%\Godot\app_userdata\Projeto XY\universos`. O instalador não copia, altera ou apaga mundos de outras instalações. Para desinstalar, feche o jogo e remova a pasta da versão e o respectivo atalho do menu Iniciar. Preserve a pasta de universos. Os avisos das dependências ficam em **licencas**.

## Para desenvolver

O repositório contém o código, a documentação, os testes e os scripts de preparação. Para começar, use uma pasta curta e gravável. A conta do GitHub precisa ter acesso ao repositório.

```bat
git clone https://github.com/KevinGuedes12/ProjetoXy.git
cd ProjetoXy
Preparar-Dev.cmd
Abrir-Dev.cmd
```

Tenha Git, Python 3.9 ou superior com o comando `python`, CMake 3.25 ou superior, Ninja e GCC MinGW-w64 x64 com C++20. O script procura primeiro as ferramentas do CLion em Program Files e depois usa o PATH. O ambiente de referência usa GCC 15.2. O CLion é opcional. Para indicar outra instalação, use o parâmetro `-ClionBin` apontando para a pasta bin do CLion.

[Prepare-Dev.ps1](../packaging/Prepare-Dev.ps1) baixa as dependências do projeto em **.tools**, confere os hashes de Godot e FastNoiseLite, verifica os commits de vcpkg e godot-cpp e compila o que estiver faltando. O primeiro preparo precisa de internet e a compilação de godot-cpp pode demorar. O script preserva instalações divergentes e informa qual pasta requer atenção. As ferramentas básicas de compilação não são instaladas automaticamente.

| Dependência | Origem |
|---|---|
| Godot | [4.8 estável para Windows x64](https://github.com/godotengine/godot-builds/releases/tag/4.8-stable) |
| godot-cpp | [Revisão 507ed9d](https://github.com/godotengine/godot-cpp/tree/507ed9d840c01a3c5b2a39af8bb4000bfac30bf5), API extraída do Godot instalado |
| FastNoiseLite | [v1.1.1](https://github.com/Auburn/FastNoiseLite/tree/v1.1.1) |
| SQLite, Zstandard, Eigen, GoogleTest e Google Benchmark | [vcpkg](https://github.com/microsoft/vcpkg/tree/9eec002df1cd109f8f104cd966a763daf9751489) com o triplet x64-mingw-static e a lista em [vcpkg.json](../vcpkg.json) |

Para verificar a instalação já preparada, use o primeiro comando abaixo. Para gerar o instalador e o hash na pasta **dist**, use o segundo. O empacotamento requer o compilador C# do .NET Framework e a pasta de licenças do MinGW, como na distribuição do CLion usada aqui.

```powershell
.\packaging\Prepare-Dev.ps1 -VerifyOnly
.\packaging\Build-Installer.ps1
```

O executável é distribuído pelos arquivos da versão no GitHub. As pastas de build, bibliotecas instaladas, históricos, bancos locais e saves pessoais ficam fora do Git. Os binários em **tests/fixtures** são amostras de teste usadas para validar a compatibilidade de versões.
