# BUCEA-SrunGuard-ESP32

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
