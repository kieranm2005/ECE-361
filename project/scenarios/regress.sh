#!/bin/sh
# regress.sh: project 19 scenario regression test.
# Runs ./serverroom on every scenario in scenarios/ and compares the trace
# with scenarios/expected/<name>.trace. Runs ./serverroom <name> --report
# for the report scenario and compares with scenarios/expected/<name>.out.
# Exits with 1 if any output differs, so that make test fails.
fail=0
for scenario in scenarios/*.txt; do
    name=$(basename "$scenario" .txt)
    if ./serverroom "$scenario" | diff - "scenarios/expected/$name.trace" > /dev/null 2>&1; then
        echo "PASS  regression $name"
    else
        echo "FAIL  regression $name"
        fail=1
    fi
    if [ -f "scenarios/expected/$name.out" ]; then
        if ./serverroom "$scenario" --report | diff - "scenarios/expected/$name.out" > /dev/null 2>&1; then
            echo "PASS  report     $name"
        else
            echo "FAIL  report     $name"
            fail=1
        fi
    fi
done
exit $fail
