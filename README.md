# Task 4 — Socket 文件传输实验

初始工程：仅 PING、QUIT 和未知命令响应已实现，其余由 A/B 开发。依据 Task-4.doc，使用 Linux/WSL、C++17、原生 POSIX TCP Socket，无第三方依赖。单客户端顺序处理，支持断开后重新连接。

## 环境与启动
Windows 推荐 WSL Ubuntu；若未安装，在管理员 PowerShell 执行 `wsl --install -d Ubuntu`，按提示重启。以下均在 Ubuntu 终端、仓库根目录运行：

```sh
sudo apt update && sudo apt install -y build-essential git
make
./server
```
另开一个 WSL 终端进入同一目录：
```sh
./client
PING
QUIT
```
应显示 OK PONG、OK。Ctrl+C 停止服务端。`make clean` 清理可执行文件。

## 协作
先读 PROTOCOL.md、TASKS.md。A 开发 src/server.cpp，B 开发 src/client.cpp。公共模块与协议不单方面修改。docs/TEST.md 为验收清单。

## Git 初始化（B 手动执行）
在 GitHub 创建空的私有仓库（不要初始化 README），邀请 A 为协作者。解压后进入 Task4-Socket：
```sh
git init -b main
git add .
git commit -m "Initialize Task4 socket skeleton"
git remote add origin <你的仓库URL>
git push -u origin main
git switch -c feature/client
```
A 接受邀请后：
```sh
git clone <仓库URL>
cd Task4-Socket
git switch -c feature/server
```
双方分别提交自己的文件并 push 对应分支，通过 PR 合并到 main，拉取最新 main 联调。Codex 不得未经明确授权执行 commit/push/tag。

## 提交注意
老师要求报告（设计及使用说明）和 .c/.cpp 源码，不要求工程文件，按 StudentID/SrcCode/ 整理。开发阶段 common.h 仅用于协作；最终可将其声明内联到三个 cpp，去掉 include common.h，再重新编译验证，仅提交 cpp。不要直接把 Git 仓库当最终提交包。
