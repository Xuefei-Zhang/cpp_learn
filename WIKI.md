# C++ 工程练习册 · 前两周

**谁负责清理，清理发生在哪一步？** 第一周用一个数组视图练习借用，第二周用两个 RAII 类型练习转移清理责任。练习采用 C++20，当前代码都在 `core/` 的三个头文件里。

[第一周任务](missions/week-01-project-bootstrap-and-value-semantics/README.md) · [第二周任务](missions/week-02-raii-and-resource-management/README.md) · [阶段 A 讲义](docs/phases/phase-a-engineering-foundation-and-object-model.md)

## 先跑通项目

从仓库根目录执行以下命令。准备好支持 C++20 的编译器、CMake 3.20 或更高版本和对应的构建工具。默认配置通过 Git 从 GitHub 获取 Catch2 v3.5.4 和 Google Benchmark v1.8.3，首次运行需要网络。

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j1
ctest --test-dir build --output-on-failure --no-tests=error
```

目前共 **21 项**，第一周 4 项、第二周 17 项。若只想追踪一次失败的所有权转移，可以加 `-R 'failed deleter transfer'`。`--no-tests=error` 能让拼错筛选条件的命令以失败结束。

### 已有依赖源码时

将 `DEPS` 指向两份已解压源码的父目录。每个依赖目录下都应该能直接找到 `CMakeLists.txt`。这两个选项也可以加到后面的检查构建中。

```bash
DEPS="$HOME/deps"
cmake -S . -B build-offline -DCMAKE_BUILD_TYPE=Debug \
  -DFETCHCONTENT_SOURCE_DIR_CATCH2="$DEPS/Catch2-3.5.4" \
  -DFETCHCONTENT_SOURCE_DIR_BENCHMARK="$DEPS/benchmark-1.8.3"
cmake --build build-offline -j1
ctest --test-dir build-offline --output-on-failure --no-tests=error
```

## 如何读代码

| 入口 | 负责什么 | 可观察的行为 |
| --- | --- | --- |
| `core/utility/span_like.hpp` | 借用连续的 `T` 元素，存储首地址和长度 | 复制视图共享元素，`index >= size()` 抛出 `std::out_of_range` |
| `core/memory/scope_guard.hpp` | 保存一次离开作用域时执行的动作 | `release()` 取消动作，重复调用安全 |
| `core/memory/unique_resource.hpp` | 保存一份资源值及其释放函数 | `get()` 借用资源，`reset()` 提前尝试释放，之后不重试 |
| `tests/core/` | 每个头文件对应一个 Catch2 测试文件 | 运行时检查清理的次数和值，编译时检查可调用性、复制、移动和异常约束 |
| `CMakeLists.txt` 与 `cmake/` | 统一 C++20、警告、依赖和运行时检查选项 | `cppml_add_test` 生成三个测试程序，CTest 按 `week01:` 和 `week02:` 发现用例 |

`missions/` 列出本周验收范围，`notes/weekly/` 记录取舍，`docs/` 包含讲义与后续规划。`static_vector_bench` 目前只注册了 `BM_week01_placeholder`，可以用它检查基准程序能否构建。第三周容器和真实的性能比较仍在计划中。

## 用一个程序观察三种生命周期

把下面的代码保存到仓库根目录外的 `/tmp/cppml-example.cpp`，从仓库根目录运行 `c++ -std=c++20 -I. /tmp/cppml-example.cpp -o /tmp/cppml-example && /tmp/cppml-example`。全部断言通过时程序正常退出，没有输出。

```cpp
#include "core/utility/span_like.hpp"
#include "core/memory/scope_guard.hpp"
#include "core/memory/unique_resource.hpp"
#include <cassert>
#include <utility>

int main() {
    int values[] = {7, 42};
    cppml::span_like<const int> view(values, 2);
    int closed = -1;
    int exits = 0;
    {
        cppml::scope_guard guard([&] { ++exits; });
        cppml::unique_resource first(view[1], [&](int& id) { closed = id; });
        auto next = std::move(first);
        first.reset();  // 旧对象已经交出清理责任
        assert(closed == -1);
        next.reset();
        assert(closed == 42 && exits == 0);
    }
    assert(exits == 1);
}
```

数组和两个计数变量的寿命都覆盖了内层作用域。视图只借用数组，两个 lambda 只借用外部变量。这里 `view[1]` 的值被复制成由 `unique_resource` 保存的整数。删除 `next.reset()` 后，清理时点会推迟到 `next` 析构，内层最后一个断言也需要相应调整。

### 为什么要先准备释放函数

假设移动句柄会把源值从 `42` 改为 `-1`。如果先移动句柄，再移动释放函数，而后者抛出了异常，目标对象没有构造完成。旧对象即使仍负责清理，也只能看到 `-1`。这时只统计“调用了一次”会漏掉问题。

`unique_resource` 按成员**声明顺序**准备释放函数，再无异常地移动资源，最后用 `std::exchange` 交出清理责任。已有对象转移失败时，源对象仍持有 `42`。首次构造时也先准备释放函数。若这一步失败，调用者传入的具名句柄尚未被移走，调用者仍负责清理。

| 事件 | 之后由谁清理 |
| --- | --- |
| 移动构造成功 | 目标接手源对象原来的状态。源对象不再清理，已取消的责任也不会恢复 |
| 移动清理对象时抛出 | 源对象保持原来的责任。清理对象本身必须在失败后仍能工作 |
| 显式调用 `reset()` | 先取消后续清理，再调用释放函数。异常传给调用者，后续调用和析构都不重试 |
| 退出作用域或发生异常展开 | 仍有责任的对象尝试清理一次。两个析构函数都为 `noexcept`，会吞掉清理异常，以保留正在传播的异常 |

## 约束和边界

- **借用。** 调用者保证底层有足够多的连续元素并活得足够久。`nullptr` 只适合长度为零的视图。越界检查发现不了悬垂指针、错误的长度或并发写入。只读元素请用 `span_like<const int>`，`const span_like<int>` 仍能写入所借用的元素。
- **转移。** 两种 RAII 包装器都只支持移动构造，禁止复制和赋值。资源值 `R` 必须能无异常移动。清理对象要能移动构造，并能以左值形式调用。释放函数接受 `R&`，守卫动作不接收参数。成员析构必须不抛异常。
- **清理对象。** 移动包装器时，如果动作或释放函数的移动可能抛出且支持复制，`std::move_if_noexcept` 会选择复制它。仅可移动的清理对象若在抛出前损坏自身，包装器无法修复它。应优先选择移动不抛异常的清理对象。
- **失败处理。** 构造成功前，调用者仍需保护原始资源。`get()` 始终返回所存值的引用，无法说明资源是否仍有效。需要获知释放错误时，请显式调用 `reset()` 并处理异常。一次尝试无法保证外部资源已成功释放。

## 检查与排错

用 GCC 或 Clang 单独建立检查目录，适合发现越界、失效访问以及其他未定义行为。句柄值被错换成 `-1` 这类逻辑错误仍要靠断言发现。

```bash
cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug \
  -DCPPML_ENABLE_ASAN=ON -DCPPML_ENABLE_UBSAN=ON
cmake --build build-san -j1
UBSAN_OPTIONS=halt_on_error=1 ctest --test-dir build-san --output-on-failure --no-tests=error
```

| 现象 | 检查方法 |
| --- | --- |
| 配置时下载依赖失败 | 用上面的离线命令，检查源码版本和目录层级。更换编译器时使用新的构建目录 |
| 没发现测试或只跑了一周 | 先完成构建，用 `ctest --test-dir build -N` 列出测试。删除 `-R` 可运行两周全部用例 |
| 配置提示 ASan 和 TSan 冲突 | 二者分开建目录。单独检查线程时只开 `CPPML_ENABLE_TSAN` |
| 编译器拒绝实例化 RAII 类型 | 检查 `R` 的移动构造是否能承诺 `noexcept`，以及清理函数能否以正确的参数被调用。不要给会抛出的函数强加 `noexcept` |
| 文档链接指向未来周次 | 用 Node.js 运行 `node --test docs/preview/*.test.mjs`。测试从 `docs/preview/preview-manifest.json` 读取页面，单独列出尚未编写的任务和术语页 |

仓库自带的文档浏览器位于 `docs/preview/`。从仓库根目录提供本地 HTTP 服务后，打开该目录的 `index.html` 即可从侧栏找到本页。页面渲染依赖外部 CDN，文档测试可独立离线运行。
