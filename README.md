# FuzzyPCFG_SM_Argon2i 分布口令哈希内存困难函数项目

## 1. 项目简介

本项目是一个基于概率上下文无关文法（PCFG）的口令强度评估系统。它包含一个高性能的 C++ 核心引擎用于模型训练和概率计算，以及一个基于 Python FastAPI 的 Web 服务，提供实时的口令评分、用户注册和登录 API，同时利用经国密算法改造的内存困难函数SM_Argon2i对用户的口令和盐值等信息进行哈希存储。

系统的核心特点是其对不同强度的口令实现不一样的保护策略，通俗来讲，即“弱口令保护更强，对强口令保护稍弱”，同时具备自适应学习能力：它能通过 `batch_update.py` 脚本，定期将线上服务收集到的新口令模式增量更新到模型中，从而使评估标准与时俱进。此外，项目还提供了基于差分隐私的工具，用于生成一个对用户隐私有更强保护的模型版本。

## 2. 技术栈

* **核心算法**: C++ 11
* **Web 服务**: Python 3.8+ / FastAPI
* **数据存储**: SQLite (用户数据), 本地文件 (模型数据)
* **口令哈希**: SM_Argon2i
* **隐私保护**: 差分隐私 (Differential Privacy)

## 3. 核心文件说明

* `fuzzypcfg.exe`: C++ 编译生成的核心程序，负责所有重度计算任务。
* `score_server.py`: 项目的Web服务入口，提供所有API接口。
* `batch_update.py`: 模型增量更新脚本，用于模型的日常维护。
* `build_cdf.py`: 预计算工具，生成 `cdf.json` 文件以归一化和加速评分。
* `add_noise.py`: **差分隐私工具**。读取原始模型，并对其频率计数添加拉普拉斯或高斯噪声，生成一个脱敏后的模型 (`models_dp/`)。
* `files/base_dic.txt`: **基础词典**。用于解析口令中的单词部分。
* `files/train_dic.txt`: **口令训练集**。训练初始模型的核心数据源。
* `models_original/`: **原始模型目录**。（经训练后）存放未经修改的、通过训练生成的模型文件。
* `models_dp/`: **差分隐私模型目录**。（经差分隐私保护后）存放由 `add_noise.py` 处理过的脱敏模型文件。
* `SM_Argon2文件夹`：**存放国密化的Argon2i**。内存困难函数，进行口令的哈希，加盐存储。

## 4. 环境准备与首次运行

请严格按照以下步骤进行首次配置和启动（以Windows电脑为例）：

### 步骤一：编译 C++ 核心程序

注：如果想要直接运行编译好的文件，那么请将compiled_file文件夹下的`fuzzypcfg.exe`放置在根目录，即`fuzzypcfg.cpp`所在目录，将`argon2.exe`文件放置在SM_Argon2文件夹里面，然后可以跳过步骤一，执行步骤二。

需要安装 MinGW-w64 （下载安装步骤见文档末尾）并将其 bin 目录（默认路径：C:\msys64\mingw64\bin）添加到系统环境变量 PATH（用于编译生成文件），之后重启电脑。

在项目根目录打开cmd终端，执行以下命令编译 C++ 源码：

```bash
g++ fuzzypcfg.cpp -o fuzzypcfg.exe -static -std=c++11 -O2
```

成功后，项目根目录下会生成 `fuzzypcfg.exe` 可执行文件。

之后打开MinGW64的终端窗口，如下图所示：
![alt text](image/image.png)
成功以后，输入如下命令编译SM_Argon2i的代码文件：

```bash
cd SM_Argon2
make
```
你将看到`argon2.exe`文件，证明编译成功！
之后切换到上一级目录
```bash
cd ..
```
### 步骤二：创建 Python 虚拟环境并安装依赖

使用虚拟环境可以避免与系统全局的 Python 包产生冲突。

1.  **创建虚拟环境**:
    在项目根目录的终端中，运行以下命令创建一个名为 `.venv` 的虚拟环境目录：
    ```bash
    py -m venv .venv
    ```

2.  **激活虚拟环境**:
    ```bash
    .venv\Scripts\activate
    ```
激活成功后，你的命令行提示符前会显示 `(.venv)`。

3. **安装依赖**:
    在**已激活**的虚拟环境中，运行以下命令安装所有必需的库：
    ```bash
    pip install -r requirements.txt
    ```

### 步骤三：训练初始模型

首先解压`files`文件夹下面的`PSM_result.zip`到`files`文件夹里面，之后使用提供的的基础词典和口令训练集来训练模型。

```bash
fuzzypcfg.exe train files/base_dic.txt files/train_dic.txt
```

命令成功后，模型文件（model_character.txt,model_digit.txt,model_letter.txt,model_special.txt,model_stats.txt）会生成在 `models_original/` 目录下。

### 步骤四：CDF

运行脚本生成 `cdf.json` 文件。
```bash
python build_cdf.py
```

### 步骤五：启动 Web API 服务

确保你的虚拟环境仍处于**激活状态**，然后启动 FastAPI 服务：

```bash
uvicorn score_server:app --reload
```

服务启动后，即可通过 API 进行交互 (默认地址: `http://127.0.0.1:8000`)。
启动会生成数据库文件users.db（可用Navicat等软件查看具体交互的口令和哈希值）。

![alt text](image/image2.png)

## 5. 可选操作

### 日常维护：模型增量更新

`score_server.py` 在运行时会将新的口令模式（包括真实口令和蜜罐词，即人为伪造的口令）记录在 `new_components.log` 中。为了让模型持续学习，需要**定期执行 `batch_update.py` 脚本**。

```bash
python batch_update.py
```
运行以后，会将日志文件中记录的组件写回到我们的训练模型中，实现更新。

### 可选操作：生成差分隐私模型

如果需要一个对用户隐私保护更强的模型版本，可以运行 `add_noise.py` 脚本。

```bash
python add_noise.py
```

此脚本会读取 `models_original/` 中的原始模型，对其添加噪声，然后将差分隐私的结果保存在 `models_dp/` 目录中（可以看到同一个命名文件组件数值不一样）。

### 步骤一的MinGW-w64安装下载步骤
访问MSYS2的网站(https://www.msys2.org/),点击红色框内的按钮进行下载（windows电脑上x86处理器选左侧按钮下载，ARM64处理器选择右侧按钮下载）
![alt text](image/image-1.png)
下载完以后，打开那个exe文件，之后一路next即可安装成功（自定义下载路径里面不要有中文）。

之后打开MSYS的终端msys2.exe（默认路径C:\msys64）在里面输入如下命令：
```bash
pacman -Syu
```
在更新过程中，它可能会提示您关闭终端。如果出现这种情况，请关闭窗口,并再次运行以下命令以确保所有内容都已更新：
```bash
pacman -Su
```
之后运行如下命令安装MinGW-w64（x86处理器的）
```bash
pacman -S mingw-w64-ucrt-x86_64-toolchain
```
