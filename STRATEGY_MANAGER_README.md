# StrategyManager - inotify配置文件监控

## 概述

StrategyManager是一个基于Linux inotify的配置文件实时监控组件，采用事件驱动机制替代传统的定时轮询方式。

## 特性

- ✅ **事件驱动**: 使用Linux inotify API实时监控文件变化
- ✅ **即时响应**: 配置文件修改后<100ms内触发回调
- ✅ **低CPU占用**: 无持续轮询，仅在文件变更时响应
- ✅ **线程安全**: 使用原子变量和互斥锁保证线程安全
- ✅ **优雅关闭**: 支持快速响应stop()调用（5秒超时）
- ✅ **资源管理**: 正确清理inotify文件描述符，无内存泄漏

## 架构设计

### 核心组件

1. **inotify监控**
   - `m_inotifyFd`: inotify文件描述符
   - `m_configWatchDesc`: 配置文件监视描述符
   - 监听事件: `IN_MODIFY | IN_CLOSE_WRITE`

2. **监控线程**
   - 使用`poll()`等待inotify事件（5秒超时）
   - 事件到达时立即解析并处理
   - 支持快速响应stop()信号

3. **回调机制**
   - 可选的`m_onConfigChangeCallback`回调函数
   - 配置重新加载成功后自动触发

### 事件处理流程

```
配置文件修改
    ↓
inotify触发IN_CLOSE_WRITE事件
    ↓
poll()返回POLLIN
    ↓
read()读取inotify_event
    ↓
解析事件并验证wd
    ↓
调用loadConfig()重新加载
    ↓
触发onConfigChangeCallback()
```

## 使用示例

### 基本使用

```cpp
#include "StrategyManager.h"

void onConfigChanged() {
    std::cout << "配置已更新！\n";
}

int main() {
    StrategyManager manager("/path/to/config.txt");
    
    manager.setOnConfigChangeCallback(onConfigChanged);
    
    if (!manager.initialize()) {
        return 1;
    }
    
    manager.start();
    
    // 主程序逻辑...
    
    manager.stop();
    return 0;
}
```

### 编译

```bash
mkdir build && cd build
cmake ..
make
```

### 运行

```bash
# 使用默认配置文件 /tmp/strategy_config.txt
./strategy_manager_demo

# 指定自定义配置文件
./strategy_manager_demo /path/to/your/config.txt
```

### 测试inotify监控

在程序运行时，修改配置文件：

```bash
# 方式1: 使用echo追加内容
echo "new_option=value" >> /tmp/strategy_config.txt

# 方式2: 使用vim编辑
vim /tmp/strategy_config.txt

# 方式3: 使用sed修改
sed -i 's/old/new/g' /tmp/strategy_config.txt
```

修改后，程序会立即检测到变化并重新加载配置。

## API文档

### StrategyManager类

#### 构造函数
```cpp
StrategyManager(const std::string& configFilePath, int checkIntervalSeconds = 5);
```
- `configFilePath`: 配置文件路径
- `checkIntervalSeconds`: 保留参数（兼容性）

#### 公共方法

| 方法 | 说明 |
|------|------|
| `bool initialize()` | 初始化inotify监控，加载配置文件 |
| `void start()` | 启动监控线程 |
| `void stop()` | 停止监控并清理资源 |
| `void setOnConfigChangeCallback(std::function<void()>)` | 设置配置变更回调 |

#### 私有方法

| 方法 | 说明 |
|------|------|
| `bool loadConfig()` | 加载配置文件（可根据需求自定义） |
| `void monitoringThread()` | 监控线程主循环 |

## 技术细节

### inotify事件

监听以下事件：
- `IN_MODIFY`: 文件内容被修改
- `IN_CLOSE_WRITE`: 文件写入后关闭（推荐用于编辑器保存）

### poll超时机制

- 超时时间: 5秒
- 目的: 保证stop()调用时能快速响应
- 超时后循环检查`m_isRunning`标志

### 资源清理顺序

1. 设置`m_isRunning = false`
2. 调用`inotify_rm_watch()`移除监视
3. 调用`close()`关闭inotify fd
4. 等待监控线程join

### 线程安全

- `std::atomic<bool> m_isRunning`: 原子运行状态标志
- `std::atomic<bool> m_isMonitoring`: 原子监控状态标志
- `std::mutex m_mutex`: 互斥锁（可用于保护配置数据）
- `std::condition_variable m_cv`: 条件变量（可用于通知机制）

## 性能优势

| 指标 | 轮询方式 | inotify方式 |
|------|---------|------------|
| CPU占用 | 持续占用（每N秒检查） | 几乎为0（仅事件触发时） |
| 响应延迟 | N秒（N=轮询间隔） | <100ms |
| 系统调用 | O(1)每N秒 | O(0)平时，事件时O(1) |
| 可扩展性 | 文件数量↑→CPU↑ | 文件数量不影响CPU |

## 注意事项

### 平台限制
- 仅支持Linux（inotify是Linux特定API）
- 跨平台需要使用条件编译（`#ifdef __linux__`）

### 系统限制
- inotify监视数限制: `/proc/sys/fs/inotify/max_user_watches`
- 文件描述符限制: `ulimit -n`

### 边界情况
- inotify fd耗尽: initialize()返回false
- 配置文件被删除: inotify会触发IN_DELETE_SELF事件
- 快速连续修改: 事件可能合并（IN_CLOSE_WRITE更可靠）

## 扩展建议

1. **跨平台支持**
   - Windows: 使用`ReadDirectoryChangesW`
   - macOS: 使用`FSEvents`

2. **多文件监控**
   - 维护`std::map<int, std::string>`映射wd到文件路径

3. **配置解析**
   - 集成JSON/YAML解析库
   - 实现配置热更新逻辑

4. **错误恢复**
   - 配置加载失败时回滚到旧配置
   - inotify错误时尝试重新初始化

## 测试用例

建议测试场景：
- ✅ 正常修改并保存
- ✅ vim编辑器保存（触发IN_CLOSE_WRITE）
- ✅ 快速连续修改
- ✅ 配置文件不存在
- ✅ inotify初始化失败
- ✅ stop()在不同时机的调用
- ✅ 多线程并发访问

## 许可证

本项目是C++20数据结构展示仓库的一部分，遵循相同的开源许可证。
