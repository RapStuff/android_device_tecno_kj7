#!/vendor/bin/sh

if [ $# -eq 1 ]; then
  cfg_file=$1
else
  exit 1
fi

if [ -f $cfg_file ]; then
  while IFS="|" read -r action arg
  do
    case $action in
      "insmod") insmod $arg ;;
      "setprop") setprop $arg 1 ;;
      "enable") echo 1 > $arg ;;
      "modprobe")
        case ${arg} in
          "-b *" | "-b") mp_opts="-b" ;;
          "*" | "")      mp_opts="" ;;
        esac
        mp_prev=-1
        mp_pass=0
        while [ ${mp_pass} -lt 6 ]; do
          mp_pass=$((mp_pass + 1))
          mp_res=" "
          mp_now=0
          while read -r mp_l mp_junk; do
            mp_res="${mp_res}${mp_l} "
            mp_now=$((mp_now + 1))
          done < /proc/modules
          mp_n=0
          mp_fail=0
          while read -r mp_mod mp_junk; do
            [ -z "${mp_mod}" ] && continue
            mp_n=$((mp_n + 1))
            mp_name=${mp_mod%.ko}
            mp_name=${mp_name//-/_}
            case "${mp_res}" in
              *" ${mp_name} "*) continue ;;
            esac
            if ! modprobe -a -d /vendor/lib/modules ${mp_opts} "${mp_mod}"; then
              mp_fail=$((mp_fail + 1))
              echo "init.insmod: pass ${mp_pass}: failed ${mp_mod}"
            fi
          done < /vendor/lib/modules/modules.load
          echo "init.insmod: pass ${mp_pass}: ${mp_fail} failed of ${mp_n} (${mp_now} loaded)"
          [ ${mp_fail} -eq 0 ] && break
          [ ${mp_now} -eq ${mp_prev} ] && break
          mp_prev=${mp_now}
        done ;;
      "modprobe1")
        mp_name=${arg%.ko}
        mp_name=${mp_name//-/_}
        mp_loaded=0
        while read -r mp_l mp_junk; do
          [ "${mp_l}" = "${mp_name}" ] && mp_loaded=1 && break
        done < /proc/modules
        if [ ${mp_loaded} -eq 0 ]; then
          modprobe -a -d /vendor/lib/modules "${arg}" || echo "init.insmod: failed ${arg}"
        fi ;;
      "waitchr")
        set -- $arg
        wc_dev=$1
        wc_sec=${2:-10}
        wc_i=0
        while [ ! -c "${wc_dev}" ] && [ ${wc_i} -lt $((wc_sec * 10)) ]; do
          sleep 0.1
          wc_i=$((wc_i + 1))
        done ;;
      "modprobe_if_chr")
        set -- $arg
        if [ -c "$1" ]; then
          modprobe -a -d /vendor/lib/modules "$2" || echo "init.insmod: failed $2"
        fi ;;
    esac
  done < $cfg_file
fi

setprop vendor.all.modules.ready 1
exit 0
