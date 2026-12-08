# 分工与同步

A：src/server.cpp，连接管理、会话工作目录、路径限制、LS/PWD/CD/MKDIR/RMDIR/TOUCH/RM/GET/PUT、异常处理。
B：src/client.cpp，连接、交互命令解析、普通响应、LS payload、GET/PUT 二进制收发、多文件顺序传输、本地文件处理。
公共：src/common.h、src/common.cpp、Makefile、PROTOCOL.md 已准备。若确需改动先同步双方。

双方开始前先 make，确认 PING/QUIT。各自可用 Python 标准库 socket 临时模拟另一端进行测试，不必等待对方。测试脚本如需保存放 docs/ 下各自命名文件，勿提交测试数据或二进制。

完成标准：无编译警告，遵守协议，全部功能和异常测试通过；双方能解释各自及对方的核心代码。合并后共同执行 docs/TEST.md。
