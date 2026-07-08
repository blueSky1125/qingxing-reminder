# ReminderApp HTTP API

供 agent（如 Claude Code）调用 ReminderApp 的本地 HTTP REST 接口。

## 基本信息

- **Base URL**：`http://127.0.0.1:8732`
- **绑定**：`127.0.0.1`（**仅本机**，无认证；不要在不可信网络中暴露）
- **认证**：无（仅本机 loopback）
- **Content-Type**：`application/json; charset=utf-8`
- **字符编码**：UTF-8
- **数据存储**：SQLite（exe 同目录 `data.db`）
- **接口设计**：纯增删改查，不做自然语言解析——自然语言由调用方自己解析

## 错误响应格式

```json
{
  "error": "错误码",
  "message": "人类可读描述"
}
```

| HTTP 状态码 | 含义 |
| --- | --- |
| 200 | 成功 |
| 201 | 创建成功（POST） |
| 400 | 请求体格式错误 / 必填字段缺失 / 字段值非法 |
| 404 | 任务不存在 |
| 500 | 服务端内部错误 |

---

## 数据模型

### 任务对象

```json
{
  "id": 1,                                          // 整数；创建后由服务端返回
  "content": "开蒙牛周会",                          // 字符串，1~200 字符
  "scheduled_at": "2026-07-03T10:30:00+08:00",     // ISO 8601，带时区
  "created_at": "2026-07-03T09:00:00+08:00",       // ISO 8601
  "created_via": "api",                              // "api" | "manual"
  "status": "pending",                               // "pending" | "done"
  "snooze_count": 0,                                 // 整数
  "completed_at": null                               // null | ISO 8601
}
```

### 字段约束

- `content` — 必填，非空字符串，≤ 200 字符
- `scheduled_at` — 必填，ISO 8601 格式**必须带时区**（推荐 `+08:00`），如 `"2026-07-03T10:30:00+08:00"`
- `status` — `pending`（待提醒）或 `done`（已完成）
- `created_via` — 创建方式（agent 调用时服务端自动写为 `"api"`，不要手动指定）
- `snooze_count` — 延后次数（agent 通常不需要修改；弹窗"10 分钟后/半小时后"由软件 UI 自己管理）
- `completed_at` — 完结时间；status=done 时服务端自动写当前时间

---

## 接口

### 1. 健康检查

```
GET /health
```

```bash
curl http://127.0.0.1:8732/health
```

响应：
```json
{"status":"ok"}
```

---

### 2. 创建任务

```
POST /tasks
```

请求体：
```json
{
  "content": "开蒙牛周会",
  "scheduled_at": "2026-07-04T09:00:00+08:00"
}
```

可选字段：
- `snooze_count`（默认 0）

```bash
curl -X POST http://127.0.0.1:8732/tasks \
  -H "Content-Type: application/json" \
  -d '{"content":"开蒙牛周会","scheduled_at":"2026-07-04T09:00:00+08:00"}'
```

响应 `201 Created`：
```json
{
  "id": 42,
  "content": "开蒙牛周会",
  "scheduled_at": "2026-07-04T09:00:00.000",
  "created_at": "2026-07-03T18:30:00.000",
  "created_via": "api",
  "status": "pending",
  "snooze_count": 0,
  "completed_at": null
}
```

错误：
- `400 invalid_content` — content 为空
- `400 invalid_scheduled_at` — scheduled_at 不是合法 ISO 8601

---

### 3. 查询任务列表

```
GET /tasks?status=pending&limit=100
```

参数：
- `status` — `pending`（默认）或 `done`
- `limit` — 1~10000，默认 1000

```bash
curl "http://127.0.0.1:8732/tasks?status=pending&limit=20"
```

响应 `200 OK`：JSON 数组
```json
[
  {"id":1,"content":"...","scheduled_at":"...","status":"pending",...},
  {"id":2,"content":"...","scheduled_at":"...","status":"pending",...}
]
```

---

### 4. 查询单条任务

```
GET /tasks/{id}
```

```bash
curl http://127.0.0.1:8732/tasks/1
```

响应 `200 OK`：单个任务对象
```json
{"id":1,"content":"...","status":"pending",...}
```

错误：
- `400 bad_id` — id 非整数
- `404 not_found` — 任务不存在

---

### 5. 修改任务

```
PUT /tasks/{id}
```

请求体：任意字段子集（只传需要修改的字段）。`id` 不可改。

```json
{
  "content": "新内容",
  "scheduled_at": "2026-07-04T15:00:00+08:00",
  "status": "done"
}
```

```bash
curl -X PUT http://127.0.0.1:8732/tasks/1 \
  -H "Content-Type: application/json" \
  -d '{"scheduled_at":"2026-07-04T15:00:00+08:00"}'
```

响应 `200 OK`：修改后的完整任务对象
```json
{"id":1,"content":"开蒙牛周会","scheduled_at":"2026-07-04T15:00:00.000",...}
```

错误：
- `400 invalid_content` — content 为空
- `400 invalid_scheduled_at` — scheduled_at 非法
- `404 not_found` — 任务不存在

> 提示：把任务标记为已完成（`status=done`）即可"完结"。`completed_at` 服务端自动写。

---

### 6. 删除单条任务

```
DELETE /tasks/{id}
```

```bash
curl -X DELETE http://127.0.0.1:8732/tasks/1
```

响应 `200 OK`：
```json
{"ok":true,"id":1}
```

错误：
- `404 not_found` — 任务不存在

---

### 7. 批量删除

```
DELETE /tasks?ids=1,2,3
```

```bash
curl -X DELETE "http://127.0.0.1:8732/tasks?ids=1,2,3"
```

响应 `200 OK`：
```json
{"ok":true,"deleted":3}
```

`deleted` 是实际删除条数（不存在的 id 不计入）。

错误：
- `400 missing_ids` — 缺少 `ids` 查询参数
- `400 empty_ids` — `ids` 解析不出任何整数

---

## 典型调用流程

### 用户："明天早上 9 点提醒我开蒙牛周会"

```bash
# 1. agent 自己解析自然语言：
#    content  = "开蒙牛周会"
#    time     = 明天 9 点 → 2026-07-04T09:00:00+08:00

# 2. 调用 API 创建
curl -X POST http://127.0.0.1:8732/tasks \
  -H "Content-Type: application/json" \
  -d '{"content":"开蒙牛周会","scheduled_at":"2026-07-04T09:00:00+08:00"}'
# → 201, id=42

# 3. 软件会在 2026-07-04 09:00 弹出全局置顶提醒窗口
```

### 用户："把今天那个蒙牛周会改到下午 3 点"

```bash
# 1. 查列表
curl "http://127.0.0.1:8732/tasks?status=pending"
# → 找到 id=42

# 2. 修改时间
curl -X PUT http://127.0.0.1:8732/tasks/42 \
  -H "Content-Type: application/json" \
  -d '{"scheduled_at":"2026-07-04T15:00:00+08:00"}'
```

### 用户："今天的所有提醒都完结"

```bash
# 1. 查所有 pending
ids=$(curl -s "http://127.0.0.1:8732/tasks?status=pending" | jq -r '.[].id' | paste -sd,)

# 2. 逐条标记完成（批量 PUT 或逐条 PUT）
for id in $(echo $ids | tr ',' ' '); do
  curl -X PUT "http://127.0.0.1:8732/tasks/$id" \
    -H "Content-Type: application/json" \
    -d '{"status":"done"}'
done
```

---

## 注意事项

1. **时间格式**：所有时间字段**必须带时区**（推荐 `+08:00`），否则按本地时区解析可能导致跨时区用户错乱。
2. **本机限制**：服务仅绑 `127.0.0.1`，不能从其他机器访问。如需远程控制请自行加 reverse proxy（不推荐）。
3. **服务状态**：ReminderApp 启动后才会监听 8732 端口；未启动时连接会被拒绝。
4. **数据持久化**：所有变更即时写入 `data.db`，进程崩溃后数据不丢。
5. **不要并发写**：HTTP 服务是单线程串行处理，并发调用安全但顺序执行。
6. **snooze_count**：弹窗"10 分钟后/半小时后"按钮会由软件 UI 自己处理（创建新任务 + 增加原任务的 snooze_count），agent 一般不需要管这个字段。

---

## 故障排查

| 现象 | 可能原因 |
| --- | --- |
| 连接被拒 | ReminderApp 未启动，或端口被占用 |
| 400 bad_json | 请求体不是合法 JSON |
| 404 not_found | 任务已删除或 id 错误 |
| 弹窗没弹出 | 软件在托盘（正常），检查任务 scheduled_at 是否在将来 |
| 弹窗位置不对 | 切到前台窗口后弹窗会出现在最上面（HWND_TOPMOST 兜底） |
