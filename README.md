# 多用户聊天室

Qt Widgets 课程实验四，基于 QTcpServer / QTcpSocket 的多线程聊天室，支持广播、私聊、在线用户列表和线程池消息投递。

## 环境

- Windows 11 64 位
- Qt 6.11.2 MinGW 64-bit
- MinGW 13.1.0
- Git

## 结构

```
chatroom.pro           subdirs 总工程
common/protocol.h      JSON 行协议编解码，server 和 client 共用
server/                服务器：界面、会话线程、线程池投递、日志线程
client/                客户端：登录页、聊天页、JSON 解析和用户列表
```

## 构建

```bash
mkdir build
cd build
qmake ../chatroom.pro -spec win32-g++ "CONFIG+=release"
mingw32-make -j8
```

生成 `build/server/release/chatserver.exe` 和 `build/client/release/chatclient.exe`，运行时需要把 `D:\Qt\6.11.2\mingw_64\bin` 加入 PATH，或者用 windeployqt 打包。

## 运行

1. 启动 `chatserver.exe`，端口默认 8888，点“启动服务器”。
2. 启动多个 `chatclient.exe`，服务器地址填 `127.0.0.1`，端口 8888，填不同昵称连接。
3. 聊天页底部“发送给”默认“所有人”，选某个在线用户就是私聊，由服务器转发。
4. 服务器窗口右侧实时显示在线用户，日志同时写入 `server.log`。

## 线程模型

- 服务器主线程：只做连接登记、用户列表和协议分发。
- 客户端会话：每个连接一个 `QThread`，`ClientSession` 用 `moveToThread` 移入，`QTcpSocket` 在会话线程里创建和读写。
- 消息投递：`QThreadPool` 4 线程并行投递，每个会话的发送带递增序号，会话线程按序号重排后写出，避免乱序。
- 日志线程：`LogThread` 继承 `QThread` 重写 `run()`，用 `QSemaphore` 做生产者消费者队列，主线程只入队，不直接写文件。

## 协议

一行一个紧凑 JSON：

- 登录：`{"type":"login","name":"Alice"}`
- 广播：`{"type":"chat","text":"你好"}`
- 私聊：`{"type":"private","to":"Bob","text":"你好"}`
- 退出：`{"type":"logout"}`
- 服务端下发：`login_ok`、`login_failed`、`user_list`、`system`、`chat`、`private`、`error`

## 已知限制

- 只监听 `127.0.0.1`，没有做局域网访问和 TLS。
- 聊天记录不持久化，客户端重连后保留本地历史，服务器不保存历史消息。
- 断线后要手动点“重新连接”，没有自动重连。
- 昵称只做长度和重名校验，没有账号密码体系。
