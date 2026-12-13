# Однокомандное обновление модуля

Для установки локальной поставки v0.4.0 и восстановления предыдущего подписанного файла см. [инструкцию владельца](diagnostic-owner.md).

Скрипт scripts/update.sh предназначен для локальной сборки и установки подписанного модуля текущего ядра Debian. Не запускает insmod/modprobe, не добавляет автозагрузку и не меняет PWM. Это намеренное ограничение до стендовой приёмки.

## Первичная настройка после открытия репозитория

```sh
sudo apt install git build-essential linux-headers-$(uname -r) kmod mokutil util-linux
git clone https://github.com/alxprgstech/alx-it8617-probe.git ~/alx-it8617-probe-git
bash ~/alx-it8617-probe-git/scripts/update.sh
```

Старые каталоги версий остаются без изменений. Требуется уже зарегистрированный MOK и ключи /root/module-signing/MOK.priv и MOK.der. См. [Secure Boot](secure-boot.md).

## Повторное обновление

```sh
bash ~/alx-it8617-probe-git/scripts/update.sh
```

По желанию алиас (для Bash):
```sh
echo 'alias alx-fan-update="bash ~/alx-it8617-probe-git/scripts/update.sh"' >> ~/.bashrc
source ~/.bashrc
alx-fan-update
```

Скрипт запускается обычным пользователем, git fetch и fast-forward-only, требует чистый main и ожидаемый origin. Сборка из зафиксированного коммита во временном каталоге, W=1, проверка имени/vermagic, проверка MOK и подпись. Установка в /lib/modules/<kernel>/updates/alx/alx_it8617_probe.ko через временный каталог, depmod и проверка пути. При ошибке установки предпринимается откат предыдущего файла и индексов. Не защищает от отключения питания или конкурентных ручных операций. Если модуль уже загружен, скрипт отказывается менять установленный файл.

Проверка:
```sh
modinfo alx_it8617_probe | grep -E '^(filename|version|vermagic|signer):'
lsmod | grep alx_it8617_probe || true
```

Не запускайте код с непроверенного коммита: обновление доверяет владельцам репозитория main и компилирует их код; подпись локальным ключом не является ревью безопасности. Скрипт пока требует испытания на ALX-3, включая отказ при ошибке сборки/подписи и откат. CI сборки модуля не заменяет это испытание.
