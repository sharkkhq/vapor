#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
sapphire=${SAPPHIRE:-$(command -v sapphire || echo ../sapphire/sapphire)}
prove=("$sapphire" prove --no-cache --target sysv_x64,aapcs64)
root=examples/custom_kv_host.asm
core=(sat_add_u32 sat_add_u64 sat_add_i64 sat_add_u64_i64 buf_range_valid buf_ranges_disjoint
      event_heap_parent event_heap_left event_heap_right event_heap_pos_valid
      make_event_handle event_handle_slot event_handle_gen)
hydro=("${core[@]}" clock_v2_clamp_mono storage_v2_flush_flags storage_v2_crash_entry_flags)
portable=(tv_sat_add tv_heap_left tv_copy_disjoint tv_flush_flags)
proven=0
unproven=0

# Check the routine inventory as well as exit status: a pruned proof must not disappear.
check() {
    local mode=$1 names=$2 output status=0 reason='' repeats=2
    shift 2
    local -n leaves=$names
    case $mode in
        equiv) repeats=1 ;;
        object) reason='routine label not found' ;;
        hydro-tv) reason='unsupported translation: IrPlannedCost has no pre-optimization IrFunc' ;;
    esac
    output=$("${prove[@]}" "$@" 2>&1) || status=$?
    if ! awk -v names="${leaves[*]}" -v repeats="$repeats" -v reason="$reason" -v rc="$status" '
        BEGIN { n=split(names, list); for (i=1;i<=n;i++) wanted[list[i]]=1 }
        /^# target:/ { target=$3; next }
        /^\[/ {
            if (reason != "") {
                if ($1 != "[UNPROVEN]" || !index($0, " -- " reason)) exit 1
                name=$2
            } else {
                if ($1 != (repeats == 1 ? "[EQUIV" : "[PROVEN")) exit 1
                name=$3
            }
            if (!wanted[name] || seen[target,name]++) exit 1
            total++
        }
        END {
            if (rc != (reason != "") || total != n*repeats) exit 1
            if (repeats == 2) for (name in wanted)
                if (!seen["sysv_x64",name] || !seen["aapcs64",name]) exit 1
        }' <<<"$output"; then
        printf 'Unexpected proof result: %s\n%s\n' "$*" "$output" >&2
        exit 1
    fi
    local count=$((repeats * ${#leaves[@]}))
    if [[ -n $reason ]]; then
        unproven=$((unproven + count))
        echo "UNPROVEN $count: $* ($reason)"
    else
        proven=$((proven + count))
        echo "PROVEN $count: $*"
    fi
}

check functional core tests/host_test.asm
# Sapphire 2.1 cannot resolve object-region labels. Require the same gengar/lib.asm
# leaves to prove through an executable root, not just the object diagnostic.
check object hydro --emit obj c_api/gengar_abi.asm
check functional hydro "$root"
for leaf in "${hydro[@]}"; do
    one=("$leaf")
    check optimizer one "$root" --only "$leaf" --opt-equiv safe
    check equiv one "$root" --only "$leaf" --equiv
    check hydro-tv one "$root" --only "$leaf" --trans-val
done
check memory portable tests/prove_transval.asm --check-mem
check translation portable tests/prove_transval.asm --check-mem --trans-val

echo "PROVEN: $proven checks (${#hydro[@]} Hydro and ${#portable[@]} portable leaves)"
echo 'BOUNDED: 0'
echo "UNPROVEN: $unproven checks (object labels and Hydro translation)"
echo 'TRUSTED: 2 external boundaries (user callbacks and host OS syscalls); 0 solver assumptions classified trusted'
