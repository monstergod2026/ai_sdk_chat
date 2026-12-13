# ai_sdk_Chat

ai_sdk_Chat 是一个使用 C++17 编写的多模型聊天 SDK，附带 HTTP 服务和网页客户端。应用可以通过统一接口调用 Ollama 和商汤 SenseNova，获取完整回复或逐段接收文本。会话保存在 SQLite 中，服务重启后可以继续对话。

[系统架构](#系统架构) · [核心设计](#核心设计) · [本地运行](#本地运行) · [HTTP 接口](#HTTP 接口) · [验证](#验证) · [项目演进与开发计划](#项目演进与开发计划)

## 项目特点

- **统一模型接口**。`ChatSDK` 负责会话和上下文，`LLMManager` 按模型名选择 Provider。各 Provider 负责构造请求、解析普通响应和流式数据。
- **流式对话**。模型每返回一段文本，服务端就通过 SSE 转发给浏览器。SDK 同时累积完整回复，生成成功后在一个事务中写入用户消息、助手回复和会话更新时间。
- **按需加载会话**。启动时不加载全部历史。侧边栏查询会话摘要，首次打开或发送消息时才加载该会话的完整历史。访问过的会话保留在内存中，直到删除、清空或进程退出。
- **按会话控制并发**。同一会话一次只处理一轮对话，不同会话可以并行请求模型。流式回复期间拒绝删除该会话。

## 系统架构

```mermaid
flowchart LR
    Web[网页客户端] -->|HTTP 请求| Server[ChatServer]
    Server -->|JSON 或 SSE| Web
    Server --> SDK[ChatSDK]
    App[C++ 应用] --> SDK
    SDK --> Sessions[SessionManager]
    Sessions --> Data[DataManager]
    Data --> DB[(SQLite)]
    SDK --> Models[LLMManager]
    Models --> Ollama[Ollama Provider]
    Models --> Sense[SenseNova Provider]
    Ollama -->|POST /api/chat| Local[Ollama 服务]
    Sense -->|POST /v1/chat/completions| Cloud[SenseNova 服务]
```

| 模块 | 主要职责 |
| --- | --- |
| [ChatSDK](sdk/src/chat_sdk.cpp) | 提供 SDK 入口，组织历史上下文，调用模型并保存完整对话 |
| [LLMManager](sdk/src/llm_manager.cpp) | 注册和选择模型，分发普通请求和流式请求 |
| [Ollama](sdk/src/ollamaqwenllm.cpp) / [SenseNova](sdk/src/sensenova_provider.cpp) | 作为 HTTP 客户端访问模型服务，解析各自的响应格式 |
| [SessionManager](sdk/src/session_manager.cpp) / [DataManager](sdk/src/data_manager.cpp) | 管理会话缓存、SQLite 查询和事务 |
| [ChatServer](server/chat_server.cpp) | 作为 HTTP 服务器提供网页、会话接口和流式响应 |
| [网页客户端](server/www/app.js) | 选择模型、管理会话、解析事件并逐段显示回复 |

## 核心设计

### 同一轮对话如何适配两种模型服务？

[ChatSDK](sdk/src/chat_sdk.cpp) 负责组装历史消息和本轮提问，[LLMManager](sdk/src/llm_manager.cpp) 根据会话绑定的模型选择 [LLMProvider](sdk/include/llmprovider.h) 实现。普通调用和流式调用共享 `sendTurn()`，各模型的协议差异由 Provider 处理。

| Provider | 上游接口 | 如何提取流式文本 | 结束标志 |
| --- | --- | --- | --- |
| [Ollama](sdk/src/ollamaqwenllm.cpp) | `POST /api/chat` | 逐行解析 JSON，提取 `message.content` | `done` 为真 |
| [SenseNova](sdk/src/sensenova_provider.cpp) | `POST /v1/chat/completions` | 读取 SSE 的 `data:` 行，提取 `choices[0].delta.content` | `[DONE]` |

一次网络读取可能只收到半行 JSON，也可能同时收到多行。两个 Provider 都将新字节追加到缓冲区，循环取出完整行，保留尚未收齐的尾部。这样模型输出的消息边界就不会依赖网络分块的大小。

### 从浏览器提问到显示回复

[ChatServer](server/chat_server.cpp) 接收浏览器的 HTTP 请求。处理这次请求时，Provider 又作为 HTTP 客户端向模型服务发起另一次请求。两条连接使用各自的响应格式。

```mermaid
sequenceDiagram
    participant B as 浏览器
    participant H as ChatServer
    participant C as ChatSDK
    participant P as Provider
    participant D as SQLite
    B->>H: POST /api/message/async
    H->>H: 检查会话并注册响应回调
    H-->>B: 响应头和初始空事件
    H->>C: sendMessageStream
    C->>P: 历史消息和本轮提问
    loop 每段增量文本
        P-->>H: callback(content, false)
        H-->>B: SSE 文本事件
    end
    P-->>C: 返回拼接后的完整回复
    C->>D: 在同一事务中保存本轮对话
    D-->>C: 提交成功
    C-->>H: 返回成功
    H-->>B: [DONE] 并结束响应体
```

[cpp-httplib](sdk/include/httplib.h) 通过 `set_chunked_content_provider()` 保存内容生成和资源释放回调。路由处理函数返回后，HTTP 库写出响应头，再调用内容生成回调。因此，注册回调时持有的锁不会覆盖模型生成过程。

HTTP/1.1 分块传输允许服务端在未知总长度时持续写入响应体。SSE 用空行分隔应用事件。[网页客户端](server/www/app.js) 使用 `fetch` 读取响应流，按事件边界拼接和解析数据，再把增量文本追加到页面。服务端在结尾只发送结束标志，无需再传一遍完整回复。

### 为什么浏览器看到文字后，历史记录里还没有这一轮？

Provider 一边调用 `callback(content, false)` 转发增量文本，一边累积完整回复。结束回调 `callback("", true)` 只表示模型输出结束。此时 SDK 还需要保存对话。

[DataManager::insertTurn()](sdk/src/data_manager.cpp) 将用户消息、助手回复和会话更新时间放入同一事务。只有提交成功后，[SessionManager::saveTurn()](sdk/src/session_manager.cpp) 才更新缓存。如果写入失败，数据库回滚，页面可能已经显示了部分或全部文本。客户端需检查 `event: error`，单独收到 `[DONE]` 不能证明保存成功。

### 同一会话如何避免两轮回复交错？

| 锁 | 保护的操作 | 持有范围 |
| --- | --- | --- |
| `ChatServer::_streamMutex` | 协调流式请求注册、删除会话和清除流式状态 | 注册函数返回时释放，清理时重新获取 |
| `Session::turnMutex` | 防止同一会话的普通和流式请求同时修改上下文 | SDK 尝试加锁，成功后持有至本轮调用结束，忙碌时直接返回失败 |
| `SessionManager::_mutex` | 保护会话缓存及快照读写 | 首次加载、复制快照和更新缓存等操作期间持有 |

同一会话的快照共享一把 `turnMutex`。SDK 拿到锁后会重新读取快照，以便使用上一轮刚提交的历史。不同会话可以同时等待模型回复，首次加载历史时仍可能因共享缓存锁而短暂等待。

### 从启动时全量加载改为按需读取

早期版本在构造 `SessionManager` 时读入所有会话和消息。即使用户只打开一个会话，服务启动时也要处理整库历史。现在按访问场景选择读取范围。

| 操作 | SQLite 与内存缓存如何配合 |
| --- | --- |
| 启动服务 | 初始化数据库，历史会话缓存为空 |
| 展示侧边栏 | 查询会话信息、消息条数和首条用户消息，避免逐个加载完整历史 |
| 首次打开历史会话或直接发送消息 | `loadSessionLocked()` 读取会话和消息，完整加载成功后才写入缓存 |
| 再次读取同一会话 | 从内存复制快照，调用者可以在锁外读取 |
| 删除未打开的会话 | 直接删除数据库记录，消息由外键级联删除，无需先加载历史 |

这项改动将读取完整历史的成本推迟到首次使用该会话时。缓存按会话保留，数据库中的条目总数与当前缓存的会话数可以不同。

## 本地运行

### 安装依赖并构建

以下命令适用于 Ubuntu 22.04 或 WSL Ubuntu，在项目根目录执行。项目使用 CMake 3.16 及以上版本，仓库已包含 [cpp-httplib](sdk/include/httplib.h)。

```bash
sudo apt update
sudo apt install -y build-essential cmake libssl-dev libsqlite3-dev \
    libjsoncpp-dev libspdlog-dev libgflags-dev libgtest-dev curl python3

cmake -S . -B build -DCMAKE_CXX_COMPILER=/usr/bin/g++
cmake --build build -j2
```

构建生成 SDK 库 `ai_chat_sdk`、服务程序 `build/server/chat_server` 和测试程序。CMake 会将 [默认配置](server/chat_server.conf) 和网页资源复制到 `build/server/`。

### 配置模型

**Ollama** 默认连接 `http://127.0.0.1:11435`，模型名为 `qwen3.5:2b-q4_K_M`。先确认目标服务可访问，并在返回的模型列表中找到要使用的名称。

```bash
curl -fsS http://127.0.0.1:11435/api/tags
```

如果本机 Ollama 监听 `11434`，将上面的端口和启动参数 `--ollama_endpoint` 一起改为对应地址。可通过 `--ollama_model_name` 指定已安装的模型。

**SenseNova** 按需启用。可在启动服务的终端设置 `SENSENOVA_API_KEY`，也可以从项目根目录运行以下脚本，按提示输入密钥。

```bash
bash server/save_key.sh
```

脚本将密钥保存在 `~/.config/ai_sdk_Chat/sensenova.key`。服务启动时依次读取 `SENSENOVA_API_KEY`、该文件和旧版变量 `DEEPSEEK_API_KEY`。没有密钥时跳过 SenseNova。密钥只在服务端配置。

### 启动服务

```bash
cd build/server
./chat_server --flagfile=chat_server.conf
```

浏览器访问 [http://127.0.0.1:8080](http://127.0.0.1:8080)。如果 BearOJ 已占用 8080，可在启动命令末尾加 `--port=18080`，然后访问 [http://127.0.0.1:18080](http://127.0.0.1:18080)。

| 参数 | 默认值 | 用途 |
| --- | --- | --- |
| `--host` | `127.0.0.1` | HTTP 监听地址 |
| `--port` | `8080` | HTTP 监听端口 |
| `--www_root` | `./www` | 网页资源目录 |
| `--ollama_endpoint` | `http://127.0.0.1:11435` | Ollama 服务地址 |
| `--ollama_model_name` | `qwen3.5:2b-q4_K_M` | 创建会话时默认选择的模型 |
| `--sensenova_endpoint` | `https://token.sensenova.cn` | SenseNova 服务地址 |
| `--temperature` | `0.7` | 采样温度 |
| `--max_tokens` | `2048` | 单次生成的 token 上限 |

**数据位置**取决于进程的工作目录。按上述方式启动会使用 `build/server/chat_sessions.db`。更换工作目录可能会打开一个新的空库，清理构建目录前请备份原库。当前服务没有用户鉴权，建议保留本机监听。

## HTTP 接口

| 方法 | 路径 | 用途 |
| --- | --- | --- |
| GET | `/api/models` | 查看已注册模型 |
| POST | `/api/session` | 创建会话，请求体为 `{"model":"模型名"}`，传 `{}` 选择默认模型 |
| GET | `/api/sessions` | 查询会话摘要，包括首条用户消息和消息数量 |
| GET | `/api/session/{id}/history` | 读取指定会话的完整历史 |
| DELETE | `/api/session/{id}` | 删除会话及其消息 |
| POST | `/api/message` | 等待模型生成完成，从 `data.response` 读取完整回复 |
| POST | `/api/message/async` | 在当前 HTTP 响应中持续接收 SSE 事件 |

## 验证

### 离线测试

从项目根目录执行，无需连接模型服务。

```bash
(cd build && ctest --output-on-failure)
```

CTest 运行 [testds.cpp](test/testds.cpp) 中的 `Offline.*` 用例，覆盖会话历史、按需缓存、事务回滚与级联删除、SenseNova 模型名和 Provider 注册。

### 发送一条流式消息

启动服务后，在另一个 Bash 终端执行。示例使用默认 Ollama 模型；如果更换了服务端口，同步修改 `base`。

```bash
set -o pipefail
base=http://127.0.0.1:8080
curl -fsS "$base/api/models"
echo

sid=$(curl -fsS "$base/api/session" -H 'Content-Type: application/json' -d '{}' |
    python3 -c 'import json, sys; print(json.load(sys.stdin)["data"]["session_id"])')

curl -fsSN "$base/api/message/async" -H 'Content-Type: application/json' \
    -d "{\"session_id\":\"$sid\",\"message\":\"请只回复 OK\"}"

curl -fsS "$base/api/session/$sid/history"
```

正常响应示例，实际分段由模型决定。

```text
data: ""

data: "OK"

data: [DONE]

```

首个空字符串是初始事件，后续文本由前端逐段追加。`[DONE]` 表示事件流结束，完整回复可以从历史接口读取。若收到 `event: error`，应按失败处理，即使后面还有 `[DONE]`。

## 当前限制

会话缓存没有容量上限。每次发送消息都会携带当前会话的完整历史，长对话会增加内存占用和模型输入长度。`GET /api/models` 只列出已注册的模型，实际连通性需要通过发送消息验证。

## 项目演进与开发计划

| 问题描述 | 解决方案 | 开发进度 |
| --- | --- | --- |
| 模型服务的响应格式不同，一次网络读取也可能只收到半条消息 | 各 Provider 分别缓冲和解析上游数据，通过统一回调传递增量文本，由 ChatServer 以 SSE 转发给浏览器。 | 已完成（2026.12） |
| 同一会话同时发起两轮请求，可能造成上下文交错 | 同一会话共享一把发送锁，忙碌时拒绝重复请求，不同会话可以并行等待模型回复。 | 已完成（2026.12） |
| 模型生成中断或写入失败，可能留下不完整的对话记录 | 收到完整回复后，在同一 SQLite 事务中写入提问、回复和会话更新时间，提交成功后更新缓存。 | 已完成（2026.12） |
| 启动时全量加载历史，即使只打开一个会话也要读取全部消息 | 列表只查摘要，首次访问时加载对应会话的历史，后续读取复用内存缓存。 | 已完成（2026.12） |
| 会话或消息过多时，首屏需要等待全部数据返回 | 分页查询会话列表和历史消息，优先显示最近消息，向上滚动时加载更早的记录。 | 预计 2026 年 12 月底 |
| 每次发送完整历史，长对话的模型输入会持续增长 | 支持按最近对话轮数配置上下文，默认仍发送完整历史，SQLite 保留全部消息。 | 预计 2027 年 1 月中旬 |
| 用户希望停止当前回复时，页面缺少主动取消入口 | 增加停止生成按钮，中断对应的模型请求并释放会话锁，避免保存未完成的回复。 | 预计 2027 年 1 月底 |
| 模型已注册却无法调用时，页面难以定位原因 | 增加连接检查，分别提示服务不可达、模型不存在和鉴权失败。 | 预计 2027 年 2 月中旬 |
| 模型需要查询外部数据时，SDK 缺少统一的工具调用接口 | 为支持 Tool Calling 的模型提供工具注册、参数校验和执行结果回传接口。 | 预计 2027 年 2 月底 |
| SQLite 文件默认位于工作目录，重建部署环境时容易遗漏历史数据 | 提供 Docker Compose 配置，将数据库目录独立挂载，容器重建后继续使用原有会话。 | 预计 2027 年 3 月中旬 |
| 项目文档分散在多个文件中，每次提问都需要手动挑选并粘贴资料 | 用 Python 和 LangChain 构建独立的文档检索服务，按章节切分 Markdown，保留文件名和章节信息，生成向量索引，通过 HTTP 返回相关片段及来源。 | 待排期 |
| 用户询问项目细节时，模型缺少文档依据，回答也难以核对 | 在 C++ SDK 中增加可选的检索增强生成（RAG）流程。提问时检索相关片段，仅将其加入本轮模型输入，网页展示来源。没有匹配内容时明确提示。 | 待排期 |

## 许可证

[Apache License 2.0](LICENSE)
