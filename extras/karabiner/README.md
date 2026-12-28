# 可选的本机键鼠桥接服务

需要单独安装并批准 Karabiner DriverKit 虚拟 HID 驱动。在仓库根目录用以下命令构建服务。驱动源码只在构建时用作依赖。

```sh
git clone --recursive https://github.com/pqrs-org/Karabiner-DriverKit-VirtualHIDDevice.git driver
git -C driver checkout 61d598f5bfd888ef47d51e6c8e95f1e92f0a9977
git -C driver submodule update --init --recursive
clang -Idriver/vendor/vendor/include -c driver/vendor/vendor/src/pqrs/osx/autorelease_pool/PQRSOSXAutoreleasePoolImpl.m -o pool.o
clang++ -std=c++23 -O2 -Isrc/platform/macos -Idriver/include -Idriver/vendor/vendor/include extras/karabiner/bridge.cpp pool.o -framework Security -framework CoreFoundation -framework Foundation -framework IOKit -o SunshineHID
```

该服务需要管理员单独部署。参数依次为登录用户的数字 UID 和允许连接的应用代码签名要求。服务通过本地套接字校验对端签名。临时签名构建每次变更后需要重新核对 CDHash。仅为已验证的应用授权。仓库不提供预置许可或自动启动系统服务的脚本。
