# 山城轨道 · 重庆轨道交通导航与运营管理

在 Windows 上使用 JDK 27、Maven 3.9、Node.js 24 和 MySQL 8.0。MySQL 非默认安装时，将 METRO_MYSQL_HOME 设为包含 bin 的安装目录。

在项目根目录打开 PowerShell 并运行

```powershell
.\start.ps1
```

打开 [山城轨道](http://127.0.0.1:8081/)。首次运行会安装前端依赖，构建页面，在本机 3307 初始化独立数据库并启动 Spring Boot。已有库不会自动重建。按 Ctrl+C 停止应用。

游客可规划路线，注册乘客可查看历史与收藏。管理员账号为 `admin`，使用约定的固定课程密码登录后进入管理工作台。此配置仅供本机演示，请勿对外开放。

- `frontend/` 包含 Vue 3 前端和地图资源。
- `backend/` 包含 Spring Boot、MyBatis 和导航算法。
- `database/` 包含建库、初始路网、视图、函数、存储过程、触发器和本地 MySQL 管理脚本。

执行 `.\database\mysql.ps1 Backup` 生成本地备份，执行 `.\database\mysql.ps1 Stop` 停止项目数据库。保留本机 runtime 和 backups 目录，不要提交到 Git。其他成员首次启动时由 SQL 创建独立的初始路网。
