# ALX-3. Установка и полный сбор IT8617E

Модуль v0.4.0 собран под Debian 13, Linux 6.12.121+deb13-amd64. Архив поставки содержит неподписанный модуль, исходники, журнал сборки и контрольные суммы. Команды для физического сервера предназначены для запуска владельцем после разрешения эксперимента.

## Обновление только CLI до v0.4.1

На ALX‑3 выполните из уже используемого клона репозитория. Подписанный и загруженный модуль v0.4.0 подходит для новой CLI.

~~~sh
git switch main
git fetch origin main
git merge --ff-only origin/main
sudo make install-cli
/usr/local/bin/it8617-diag --version
sudo /usr/local/bin/it8617-diag doctor
~~~

Ожидаются CLI 0.4.1, модуль 0.4.0 и владелец A35–A36 alx_it8617_probe. Родительские PCI/PNP видны в resource_parents. Ready требует подтверждённого владельца, отсутствия блокирующих конфликтов и it87, согласованного снимка и однозначного CPU Tctl ниже 60 °C.

## 1. Проверка и сборка

Выполните из корня распакованной поставки в Bash. При совпадении vermagic используйте подготовленный файл. Для рабочего дерева без готового файла выполните make W=1 перед проверкой modinfo.

~~~sh
set -e
sha256sum -c SHA256SUMS
kernel=$(uname -r)
sudo apt-get install --no-install-recommends \
  build-essential "linux-headers-$kernel" kmod mokutil python3
if [ "$(modinfo -F vermagic ./alx_it8617_probe.ko | cut -d ' ' -f1)" != "$kernel" ]; then
  make clean
  make W=1
fi
modinfo ./alx_it8617_probe.ko
test "$(modinfo -F version ./alx_it8617_probe.ko)" = 0.4.0
test "$(modinfo -F vermagic ./alx_it8617_probe.ko | cut -d ' ' -f1)" = "$kernel"
test "$(modinfo -F source_sha256 ./alx_it8617_probe.ko)" = "$(sha256sum alx_it8617_probe.c | cut -d ' ' -f1)"
~~~

## 2. Подпись и установка

Подпишите копию существующим доверенным ключом на ALX‑3.

~~~sh
mokutil --sb-state
sudo mokutil --test-key /root/module-signing/MOK.der
cp ./alx_it8617_probe.ko ./alx_it8617_probe.signed.ko
sudo "/lib/modules/$kernel/build/scripts/sign-file" sha256 \
  /root/module-signing/MOK.priv /root/module-signing/MOK.der \
  ./alx_it8617_probe.signed.ko
modinfo ./alx_it8617_probe.signed.ko | grep -E '^(name|version|vermagic|signer|sig_hashalgo):'
test -n "$(modinfo -F signer ./alx_it8617_probe.signed.ko)"
~~~

Ниже используется путь существующего update.sh. Остановите пользовательские наблюдения за старым модулем перед его выгрузкой.

~~~sh
target="/lib/modules/$kernel/updates/alx/alx_it8617_probe.ko"
old=$(modinfo -n alx_it8617_probe 2>/dev/null || true)
if [ -n "$old" ] && [ "$(realpath "$old")" != "$(realpath -m "$target")" ]; then
  printf 'Existing module at %s. Resolve module path before proceeding.\n' "$old" >&2
  exit 1
fi
if [ -d /sys/module/alx_it8617_probe ]; then
  sudo modprobe -r alx_it8617_probe
fi
if sudo test -f "$target"; then
  sudo test ! -e "$target.before-0.4.0"
  sudo cp -a -- "$target" "$target.before-0.4.0"
fi
sudo install -Dm0644 ./alx_it8617_probe.signed.ko "$target.new"
sudo mv -T -- "$target.new" "$target"
sudo depmod "$kernel"
test "$(realpath "$(modinfo -n alx_it8617_probe)")" = "$(realpath "$target")"
sudo make install-cli
sudo modprobe alx_it8617_probe bench_only=0
sudo /usr/local/bin/it8617-diag doctor
~~~

Если modprobe завершился ошибкой, сохраните вывод команды и выполните откат ниже. Если doctor возвращает ready: false, проверьте список blockers до запуска наблюдения.

## 3. Полная диагностика и повторный архив

Запускайте под обычной нагрузкой или в простое. Требуется новый выходной каталог. Допустимые значения phase также включают idle, warming и cooldown.

~~~sh
sudo /usr/local/bin/it8617-diag collect-all \
  --duration 20m --interval 5s --phase normal-load --output it8617-normal
~~~

Каталог доступен вызвавшему sudo пользователю. В нём будут начальный снимок, CSV, JSONL, анализ, сравнение с десятью предыдущими строками и профилями BIOS, отчёты RU/EN, черновик письма и IT8617E-followup.zip. Заключительный снимок выполняется после серии без защитной остановки. Код 2 означает частичный сбор, блокировку перед запуском или защитную остановку. Код 130 означает прерывание.

Observe и collect-all сохраняют вывод предварительной проверки в doctor.json. Если Tctl достигает 60 °C на очередном снимке, источник пропадает или контекст становится несогласованным, команды останавливают опрос. Состояние stopped и stop_reason записываются в experiment.json, уже полученные строки остаются доступны. 60 °C — консервативный порог эксперимента.

~~~sh
sudo /usr/local/bin/it8617-diag snapshot --format text
sudo /usr/local/bin/it8617-diag observe \
  --duration 20m --interval 5s --phase idle --output it8617-idle
it8617-diag compare --input it8617-normal --against it8617-idle
it8617-diag compare --input it8617-normal --profile 1
it8617-diag analyze --input it8617-normal
it8617-diag report --input it8617-normal
it8617-diag bundle --input it8617-normal
~~~

Чтобы пометить естественное изменение обстановки, используйте номер строки CSV/JSONL из той же серии. Для независимого измерения подставьте фактические обороты, метод и известный разъём.

~~~sh
it8617-diag mark --input it8617-normal --sample 12 --note 'Natural workload resumed'
it8617-diag mark --input it8617-normal --sample 12 --rpm 1650 --source optical --header CFAN
it8617-diag report --input it8617-normal
it8617-diag bundle --input it8617-normal
~~~

Число 1650 приведено как пример синтаксиса. Флаг verified-input используйте при независимом установлении связи физического вентилятора с таховходом Fan5. Свободный текст отметок сохраняется локально. [Протокол и форматы](diagnostic-protocol.md).

## 4. Выгрузка и откат

~~~sh
sudo modprobe -r alx_it8617_probe
~~~

Чтобы вернуть подписанный файл из шага 2, выполните:

~~~sh
kernel=$(uname -r)
target="/lib/modules/$kernel/updates/alx/alx_it8617_probe.ko"
if [ -d /sys/module/alx_it8617_probe ]; then
  sudo modprobe -r alx_it8617_probe
fi
sudo test -f "$target.before-0.4.0"
sudo cp -a -- "$target.before-0.4.0" "$target.restore"
sudo mv -T -- "$target.restore" "$target"
sudo depmod "$kernel"
modinfo -F version alx_it8617_probe
modinfo -F signer alx_it8617_probe
sudo modprobe alx_it8617_probe bench_only=0
~~~

При первичной установке без прежнего файла выгрузите модуль и удалите установленный файл командой sudo rm -- "$target", затем выполните sudo depmod "$kernel". Для v0.3.4 доступен прежний сборщик scripts/observe.py. Сохранённые результаты v0.4.0 анализируются независимо от загрузки модуля.
