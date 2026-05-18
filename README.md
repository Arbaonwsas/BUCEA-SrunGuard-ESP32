# BUCEA-SrunGuard-ESP32

普通 ESP32 开发板上的 BUCEA 深澜/Srun 校园网自动认证固件。

ESP32 连接到路由器的 LAN 侧 WiFi，然后通过路由器向 BUCEA 深澜认证网关发送登录请求。对于常见的路由器 NAT 拓扑，校园网认证系统看到的是路由器侧的网络身份，因此认证成功后，路由器以及路由器下面的设备都会恢复联网。

这个项目适合解决宿舍路由器校园网会话掉线后需要手动重新认证的问题。

## 中文说明

### 工作方式

- ESP32 连接你的路由器 WiFi，不直接连接校园网 WiFi。
- ESP32 定时访问 BUCEA 深澜认证接口，检测当前在线账号。
- 如果离线，自动使用配置好的校园网账号重新登录。
- 如果发现当前在线的是其他账号，先尝试通过深澜 DM 下线接口注销旧账号，再登录配置账号。
- 如果当前已经是配置账号，则只保持定时检测，不重复登录。

### 配置

复制配置模板：

```bash
cp include/secrets.example.h include/secrets.h
```

修改 `include/secrets.h`：

```cpp
#define ROUTER_WIFI_SSID "你的路由器WiFi名称"
#define ROUTER_WIFI_PASSWORD "你的路由器WiFi密码"

#define SRUN_USERNAME "你的校园网账号"
#define SRUN_PASSWORD "你的校园网密码"
```

默认情况下，固件会在启动时检查当前在线账号：

```cpp
#define SRUN_FORCE_LOGIN_ON_BOOT 1
#define SRUN_LOGOUT_OTHER_USER_ON_BOOT 1
```

如果路由器当前认证的是别人的账号，ESP32 会先尝试下线旧账号，再登录你的账号。

`SRUN_MD5_EMPTY_PASSWORD` 默认保持为 `1`，这是为了兼容本项目移植来源中的 BUCEA Python 脚本行为。如果你的网关需要标准深澜 `HMAC-MD5(password, token)` 行为，可以改为 `0` 再试。

### 编译和烧录

默认板型是 `esp32dev`，适合常见 ESP32 DevKit 开发板。

```bash
pio run
pio run -t upload
pio device monitor
```

如果需要指定串口，例如 `COM6`：

```bash
pio run -t upload --upload-port COM6
pio device monitor --port COM6 --baud 115200
```

### 注意事项

- ESP32 必须连接路由器的 LAN 侧 WiFi，而不是直接连接校园网 WiFi。
- 路由器本身需要能访问 `10.1.1.131` 认证服务器。
- 这个项目的目标是让路由器侧会话保持在线，不是把 ESP32 做成软路由。
- 如果学校网关策略变更，接口参数可能需要重新适配。

### 致谢

本项目的登录流程、加密算法和 BUCEA 深澜认证行为，主要参考并移植自学长的 Python 项目：

[SudoShutdownNow/BUCEA-srun-login-script](https://github.com/SudoShutdownNow/BUCEA-srun-login-script)

感谢学长把 BUCEA 校园网认证脚本开源出来，给后续移植到 ESP32 提供了非常清晰的基础。

原 BUCEA Python 项目也致谢了
[coffeehat/BIT-srun-login-script](https://github.com/coffeehat/BIT-srun-login-script)
和相关深澜认证分析工作。本仓库延续这条开源链路，但重点放在普通 ESP32 开发板上的自动保活固件。

### 许可证

MIT

---

## English Version

PlatformIO + Arduino firmware for a normal ESP32 development board that keeps a
router-side BUCEA Srun campus network session online.

The ESP32 connects to your router WiFi, then sends the BUCEA/Srun portal login
request through the router. In a typical router NAT setup, the campus portal
sees the router-side network identity, so a successful login restores internet
access for the router.

## Credits

This project is an ESP32/Arduino firmware adaptation built from the login flow,
encryption routines, and BUCEA portal behavior studied in
[SudoShutdownNow/BUCEA-srun-login-script](https://github.com/SudoShutdownNow/BUCEA-srun-login-script).
Thanks to the senior who made that Python script available for BUCEA students.

The original BUCEA Python project also credits
[coffeehat/BIT-srun-login-script](https://github.com/coffeehat/BIT-srun-login-script)
and related Srun analysis work. This repository continues that chain, but focuses
on a small embedded board that keeps a router-side session alive automatically.

## Configure

Copy:

```bash
cp include/secrets.example.h include/secrets.h
```

Edit `include/secrets.h`:

```cpp
#define ROUTER_WIFI_SSID "your-router-wifi"
#define ROUTER_WIFI_PASSWORD "your-router-wifi-password"
#define SRUN_USERNAME "your-campus-account"
#define SRUN_PASSWORD "your-campus-password"
```

Keep `SRUN_MD5_EMPTY_PASSWORD` as `1` unless your portal requires the standard
Srun `HMAC-MD5(password, token)` behavior.

By default the firmware forces one configured-account login at boot:

```cpp
#define SRUN_FORCE_LOGIN_ON_BOOT 1
#define SRUN_LOGOUT_OTHER_USER_ON_BOOT 1
```

This is useful when the router is currently authenticated with someone else's
campus account. The ESP32 first tries to log out the detected online account,
then logs in with `SRUN_USERNAME`.

## Build and Upload

```bash
pio run
pio run -t upload
pio device monitor
```

The default board is `esp32dev`, which matches common ESP32 DevKit boards.

## Notes

- The ESP32 must connect to the router's LAN-side WiFi, not the campus WiFi.
- The router must already be able to reach `10.1.1.131` before authentication.
- If the portal only authenticates the ESP32 itself instead of the router, this
  topology will not restore internet for other devices. Most NAT router setups
  authenticate the router-side IP/MAC, which is the useful case here.

## License

MIT
