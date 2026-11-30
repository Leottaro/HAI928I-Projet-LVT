mode=${1:-Release}
if [ "$#" -gt 0 ]; then
    shift
fi

if ./compile.sh $mode; then
    echo "Executing $mode project..."
    if [ "$mode" = "Debug" ] && command -v gdb >/dev/null 2>&1; then
        gdb -batch -ex run -ex 'thread apply all bt' --args bin/projet3d
    else
        bin/projet3d "$@"
    fi
fi