# Подпись модулей

Для локальной поставки v0.4.0 используйте [проверку бинарника и подпись копии](diagnostic-owner.md).

На ALX-3 сертификат ALX-3 Kernel Module Signing уже зарегистрирован в MOK, Secure Boot включён, lockdown integrity. Не генерировать новый ключ для каждой версии.

```sh
make W=1 &&
sudo /lib/modules/$(uname -r)/build/scripts/sign-file \
  sha256 /root/module-signing/MOK.priv \
  /root/module-signing/MOK.der alx_it8617_probe.ko
modinfo ./alx_it8617_probe.ko | grep -E 'version:|vermagic|signer:'
sudo mokutil --test-key /root/module-signing/MOK.der
mokutil --sb-state
```

Приватный ключ хранить только в защищённом каталоге root, не отправлять в GitHub, CI, чат или артефакты. Подпись подтверждает доверие к модулю, но не его аппаратную безопасность. Не отключать Secure Boot для диагностики.
