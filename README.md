# 重庆轨道导航 V1.0

数据结构课程实验。系统把校园导游的多维最短路问题迁移到重庆轨道交通场景，用 C++17 构建多权重有向图，以 Vue 3、TypeScript 和 SVG 提供浏览器界面。本版本采用本地 JSON 快照，可用单个 C++ 进程提供前端和 API。

## Windows 启动

在项目根目录打开 PowerShell。

```powershell
.\start.ps1
```

打开 [本地导航](http://127.0.0.1:8080)。按 `Ctrl+C` 关闭服务。若需强制重建，用 `.\start.ps1 -Build`。若 8080 已被占用，用 `.\start.ps1 -Port 8081`，并打开对应端口。

已有编译产物时，脚本直接运行。首次从源码构建需要 CMake 3.20 或更高版本、支持 C++17 的编译器（Windows 可用 MSYS2 MinGW-w64 或 Visual Studio Build Tools）和 Node.js 20.19 或更高版本。将所选编译器和 CMake 加入 `PATH`。Node 包由 `package-lock.json` 锁定，首次安装使用 npm；C++ HTTP 和 JSON 头文件及许可证已随项目提供。

Windows MinGW 手动构建和验收命令如下。

```powershell
npm.cmd --prefix frontend ci
npm.cmd --prefix frontend run build
cmake -S . -B build/windows -G 'MinGW Makefiles' -DCMAKE_BUILD_TYPE=Release
cmake --build build/windows --parallel
ctest --test-dir build/windows --output-on-failure
.\build\windows\metro_server.exe
```

用 Visual Studio CMake 生成器时，可省略 `-G 'MinGW Makefiles'`，构建和测试分别追加 `--config Release`、`-C Release`，并使用 `build/windows/Release/metro_server.exe`。Linux 或 macOS 可将 CMake 输出目录设为 `build/native`，并从项目根目录运行 `./build/native/metro_server`。

## 实验演示

1. 在「路线规划」使用默认的朝天门 → 重庆北站南广场，选择 Dijkstra 或 Floyd，查询单条路线或点击「三维路线对比」。三种策略为最短距离、最少时间、最少换乘。展开步骤可查看逐边距离和时间，参考票价按起终点的最短计费里程显示。
2. 在「站点查询」搜索站名，查看所属线路、相邻乘车区间和附件标注的设施，也可设置起点或终点。
3. 在「数据维护」新增站点和线路、维护站点归属、编辑双方向的乘车和换乘边。可以停用数据来验证重规划。有关联数据的删除需要在界面勾选级联选项。

初始快照有 282 站、16 条线路记录、345 个站点—线路状态、660 条有向乘车边和 138 条有向换乘边。距离、估算时间和参考票价的计算口径见 [实验数据说明](data/sources.md)。
课程实施规划可查阅 [设计规划](docs/design.md)。

## 图与算法

| 模块 | 实现 |
| --- | --- |
| `backend/metro.*` | 用 `StationLine` 表示顶点，同一个换乘站在不同线路上有不同的顶点。邻接表的每一行保存从该顶点出发的边下标 |
| `backend/shortest_path.cpp` · Dijkstra | 将起点站的各在用线路顶点设为 0，每轮扫描选出代价最小的未确定顶点，遍历邻接表松弛出边，再沿前驱边恢复路线 |
| `backend/shortest_path.cpp` · Floyd | 直接用二维 `vector` 保存 `distance_[i][j]` 和 `firstEdge_[i][j]`。三重循环逐个加入中转顶点，查询时沿首跳边恢复路线 |
| `backend/repository.*` | 验证候选数据，重建图，安全替换 JSON，保留上一份快照并发布新版本 |
| `backend/route_api.*` | 将算法路径转换成乘车分段、换乘动作及边权，提供性能测试和演示数据 |
| `frontend/src/` | 路线规划、地图、站点查询和数据维护，路径计算由 C++ 提供 |

Dijkstra 的扫描实现时间为 `O(V² + E)`，额外空间为 `O(V)`。Floyd 预计算为 `O(V³)` 时间和 `O(V²)` 空间。`V` 为站点—线路状态数，`E` 为有向边数。后端性能接口分别返回 Floyd 预计算时间、缓存查询时间和两张矩阵的元素占用空间。接口的不可达权重为 JSON `null`，启用站点的同站查询权重为 0。

## 本地快照与演示隔离

初始快照是 `data/seed/metro.json`。第一次提交维护后产生 `data/runtime/metro.json`。可单独启动一份演示快照，保留现有实验数据。

```powershell
.\build\windows\metro_server.exe 8081 . build/demo-metro.json
```

服务绑定本机回环地址。`GET /api/network` 返回每个站点的 `station_codes`，`GET /api/stations/code/01001` 按五位编号查询站点。`POST /api/route` 可传 `start_station_code` 和 `end_station_code`，如 `"01001"` 和 `"01002"`，也接受已有的内部 ID 字段。`mode` 和 `algorithm` 分别指定目标和求解算法。详细结果含边 ID、权重、站点序列、分段及图版本。
