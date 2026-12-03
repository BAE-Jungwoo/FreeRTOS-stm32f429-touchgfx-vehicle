"""수정 전/후 main.c 동작 비교 시험.

두 버전의 Core/Src/main.c를 PC gcc로 컴파일해 fake_rtos.c와 링크하고,
같은 시드의 무작위 입력으로 태스크를 실행해 기록이 한 줄도 다르지 않은지 비교한다.

사용 예:
    python Tests/equivalence/run_equivalence.py              # 기준 f202da8 vs 작업 트리
    python Tests/equivalence/run_equivalence.py --seeds 300
    python Tests/equivalence/run_equivalence.py --mutants     # 일부러 넣은 버그를 잡는지 확인
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))

INCLUDES = [
    os.path.join(HERE, 'stub'),
    'Core/Inc',
    'Drivers/STM32F4xx_HAL_Driver/Inc',
    'Drivers/CMSIS/Device/ST/STM32F4xx/Include',
    'Drivers/CMSIS/Include',
    'Middlewares/Third_Party/FreeRTOS/Source/include',
    'Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2',
    'Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F',
    'TouchGFX/App',
    'TouchGFX/gui/include',
    'Drivers/BSP',
]
CFLAGS = ['-std=gnu11', '-O0', '-w', '-DUSE_HAL_DRIVER', '-DSTM32F429xx']

# 의도한 차이: 좌/우 분기를 합치며 우측 타이머 실패 로그를 좌측 문구로 통일했다.
KNOWN_LOG_RENAMES = [('LOG "turn timer start failed"', 'LOG "Turn timer start failed"')]

MODES = ['control', 'warning', 'health', 'sensor']
FIXED_MODES = ['stale', 'normal']

# 의도한 동작 변경(2번 묶음 A): 켠 지 5초가 안 된 방향지시등에 온 취소 명령은 무시한다.
# 기준 커밋들은 이 명령으로 지시등을 껐으므로 기록이 이 로그 줄에서 갈라진다.
STALE_LOG = 'LOG "Stale turn cancel ignored"'
TIMER_START_RE = re.compile(r'^\s*(\d+) TIMER_START ticks=(\d+)$')


def check_stale_point(new_lines, idx):
    """갈라진 줄이 늦은 취소 무시이고, 실제로 마지막 타이머 시작 뒤 5초가 안 지났는지 기록만으로 확인한다."""
    line = new_lines[idx]
    if not line.endswith(STALE_LOG):
        return False
    at = int(line.split()[0])
    for prev in reversed(new_lines[:idx]):
        m = TIMER_START_RE.match(prev)
        if m:
            return at - int(m.group(1)) < int(m.group(2))
    return False

# 일부러 넣는 버그. 시험이 이것들을 잡아내야 의미가 있다.
MUTANTS = [
    ('깜빡임 토글 조건 반전', '(periods & 1U) != 0U', '(periods & 1U) == 0U'),
    ('과속 해제 기준 변경', 'state.speedKmh <= APP_OVERSPEED_OFF', 'state.speedKmh < APP_OVERSPEED_OFF'),
    ('비상등 중 방향지시등 무시 제거',
     '(command == APP_CMD_TURN_LEFT || command == APP_CMD_TURN_RIGHT) &&\n               state.turnSignal == APP_TURN_HAZARD',
     '0'),
    ('자동 해제 타이머 재시작 누락', '  if (osTimerStart(turnCancelTimerHandle, cancelTicks) != osOK)',
     '  if (0)'),
    ('늦은 취소 판정 제거', '(osKernelGetTickCount() - turnStartTick) >= turnCancelTicks', '1'),
    ('켠 시각 기록 누락', '  *turnStartTick = startTick;\n', '\n'),
    ('상태 신호 누락(제어)', '    ReportHealth(APP_HEALTH_CONTROL_BIT);\n', '\n'),
    ('IWDG 갱신 조건 완화', '(flags & osFlagsError) == 0U && ', ''),
    ('센서 필터 비율 변경', 'const int SMOOTH_SHIFT = 3;', 'const int SMOOTH_SHIFT = 2;'),
    ('헤드라이트 자동 꺼짐 기준 변경', 'state.ambientRaw > APP_LIGHT_OFF_THRESHOLD', 'state.ambientRaw >= APP_LIGHT_OFF_THRESHOLD'),
]


def run(cmd, **kw):
    return subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, encoding='utf-8', errors='replace', **kw)


def git_show(ref, path):
    r = run(['git', 'show', '%s:%s' % (ref, path)])
    if r.returncode != 0:
        sys.exit('git show 실패: %s' % r.stderr)
    return r.stdout


def prepare(src, drop=None):
    """시험 빌드용으로 main.c를 고친다. 원본 저장소 파일은 건드리지 않는다."""
    src = src.replace('\r\n', '\n')
    assert src.count('__disable_irq();') == 1
    src = 'void harness_error_handler(void);\n' + src.replace('__disable_irq();', 'harness_error_handler();')
    if drop == 'sensor-old':
        old = '#define APP_HEALTH_TEST_DROP_SENSOR 0\n'
        assert src.count(old) == 1
        src = src.replace(old, '#define APP_HEALTH_TEST_DROP_SENSOR 1\n')
    elif drop is not None:
        old = '#define APP_HEALTH_TEST_DROP_MASK   0U\n'
        assert src.count(old) == 1
        src = src.replace(old, '#define APP_HEALTH_TEST_DROP_MASK   %s\n' % drop)
    return src


def build(src, name, workdir):
    c_path = os.path.join(workdir, name + '_main.c')
    with open(c_path, 'w', encoding='utf-8') as f:
        f.write(src)
    inc = ['-I' + os.path.join(ROOT, p) if not os.path.isabs(p) else '-I' + p for p in INCLUDES]
    objs = []
    for c, o in [(c_path, name + '_main.o'), (os.path.join(HERE, 'fake_rtos.c'), name + '_fake.o')]:
        out = os.path.join(workdir, o)
        r = run(['gcc', '-c'] + CFLAGS + inc + ['-Dmain=fw_main' if c == c_path else '-DHARNESS', c, '-o', out])
        if r.returncode != 0:
            sys.exit('컴파일 실패 %s\n%s' % (c, r.stderr[-3000:]))
        objs.append(out)
    exe = os.path.join(workdir, name + '.exe')
    # 시험에서 실행되지 않는 초기화·드라이버 함수는 링크만 되게 빈 함수로 채운다.
    # (이 환경의 링커는 미정의 심볼 목록을 출력하지 않아 nm으로 직접 계산한다.)
    undefined, defined = set(), set()
    for o in objs:
        out = run(['nm', o]).stdout
        for line in out.splitlines():
            parts = line.split()
            if len(parts) == 2 and parts[0] == 'U':
                undefined.add(parts[1])
            elif len(parts) == 3 and parts[1] in 'TDBCR':
                defined.add(parts[2])
    missing = sorted(s for s in undefined - defined
                     if re.match(r'(HAL_|MX_|TouchGFX_|ili9341|os[A-Z])', s))
    stub_c = os.path.join(workdir, name + '_stubs.c')
    with open(stub_c, 'w') as f:
        for sym in missing:
            f.write('int %s(void) { return 0; }\n' % sym)
    r = run(['gcc'] + objs + [stub_c, '-o', exe])
    if r.returncode != 0:
        sys.exit('링크 실패 %s\n%s' % (name, r.stderr[-3000:]))
    return exe, missing


def execute(exe, mode, seed):
    r = subprocess.run([exe, mode, str(seed)], capture_output=True, text=True, timeout=60)
    if r.returncode != 0:
        raise RuntimeError('%s %s %d 실행 실패: %s' % (exe, mode, seed, r.stderr))
    return r.stdout


def normalize(text):
    for a, b in KNOWN_LOG_RENAMES:
        text = text.replace(a, b)
    return text


def first_diff(a, b):
    la, lb = a.splitlines(), b.splitlines()
    for i in range(max(len(la), len(lb))):
        x = la[i] if i < len(la) else '<끝>'
        y = lb[i] if i < len(lb) else '<끝>'
        if x != y:
            return i + 1, x, y
    return None


def compare(old_exe, new_exe, modes, seeds, quiet=False, transform_new=None, allow_stale=False):
    """모든 모드와 시드에서 기록이 같으면 None, 다르면 첫 차이를 돌려준다.

    allow_stale이면 늦은 취소 무시(의도한 변경) 지점에서 갈라진 시드는 그 앞까지만 비교하고 따로 센다.
    """
    stats = {}
    for mode in modes:
        lines = 0
        stale = 0
        for seed in range(seeds):
            a = normalize(execute(old_exe, mode, seed))
            b = execute(new_exe, mode, seed)
            if transform_new:
                a, b = transform_new(a, b)
            if a != b:
                diff = first_diff(a, b)
                if allow_stale and check_stale_point(b.splitlines(), diff[0] - 1):
                    stale += 1
                    lines += diff[0] - 1
                    continue
                return (mode, seed) + diff, stats
            lines += a.count('\n')
        stats[mode] = (lines, stale)
        if not quiet:
            if stale:
                print('  %-8s 시드 %d개 중 %d개 일치, %d개는 늦은 취소 무시 지점까지 일치 (기록 %d줄)'
                      % (mode, seeds, seeds - stale, stale, lines))
            else:
                print('  %-8s 시드 %d개 일치 (기록 %d줄)' % (mode, seeds, lines))
    return None, stats


def gpio_after(lines, tick, pin):
    """tick 이후 해당 방향지시등 GPIO가 한 번이라도 켜졌는지."""
    for l in lines:
        parts = l.split()
        if len(parts) == 3 and parts[1] == 'GPIO' and int(parts[0]) > tick and parts[2] == pin + '=1':
            return True
    return False


def check_fixed_scenarios(old_exe, new_exe):
    """좌측을 켠 뒤 5초 자동 해제 직전에 우측을 누르는 경우(stale)와 좌측만 켜고 기다리는 경우(normal)."""
    results = []
    a = execute(old_exe, 'normal', 0)
    b = execute(new_exe, 'normal', 0)
    bl = b.splitlines()
    ok = (a == b and STALE_LOG not in b and 'TIMER_EXPIRE' in b
          and not gpio_after(bl, 5100, 'LEFT') and not gpio_after(bl, 5100, 'RIGHT'))
    results.append(('normal', ok, '좌측만 켜면 수정 전과 기록이 같고 5초 뒤 자동으로 꺼짐'))

    al = execute(old_exe, 'stale', 0).splitlines()
    bl = execute(new_exe, 'stale', 0).splitlines()
    old_bug = not gpio_after(al, 5100, 'RIGHT')
    new_keeps = (any(l.endswith(STALE_LOG) for l in bl) and gpio_after(bl, 5100, 'RIGHT')
                 and not gpio_after(bl, 10100, 'RIGHT'))
    results.append(('stale', old_bug and new_keeps,
                    '수정 전은 우측이 바로 꺼짐(%s), 수정 후는 우측이 켜진 뒤 다음 자동 해제(10100)에 꺼짐(%s)'
                    % ('확인' if old_bug else '아님', '확인' if new_keeps else '아님')))
    return results


def summarize_events(exe, mode, seeds):
    """시험이 실제로 여러 경로를 밟았는지 보이기 위해 사건 종류별 횟수를 센다."""
    counts = {}
    for seed in range(seeds):
        for line in execute(exe, mode, seed).splitlines():
            parts = line.split()
            if len(parts) < 2:
                continue
            key = parts[1]
            if key == 'LOG':
                key = 'LOG ' + line.split('"')[1].split(':')[0][:30]
            elif key == 'WRITE':
                key = 'WRITE ' + parts[2]
            elif key == 'GPIO':
                key = 'GPIO ' + parts[2].split('=')[0]
            elif key == 'GUI_POST':
                key = 'GUI_POST ' + parts[-1]
            elif key == 'TIMER_START':
                key = 'TIMER_START' + (' FAIL' if parts[-1] == 'FAIL' else '')
            counts[key] = counts.get(key, 0) + 1
    return counts


MODEL_INCLUDES = [
    'TouchGFX/gui/include',
    'Middlewares/ST/touchgfx/framework/include',
    'TouchGFX/generated/gui_generated/include',
    'TouchGFX/generated/texts/include',
    'TouchGFX/generated/fonts/include',
    'TouchGFX/generated/images/include',
] + INCLUDES


def build_model(model_src, name, workdir):
    cpp = os.path.join(workdir, name + '_Model.cpp')
    with open(cpp, 'w', encoding='utf-8') as f:
        f.write(model_src)
    inc = ['-I' + (p if os.path.isabs(p) else os.path.join(ROOT, p)) for p in MODEL_INCLUDES]
    flags = ['-std=gnu++14', '-O0', '-w', '-fpermissive', '-DUSE_HAL_DRIVER', '-DSTM32F429xx']
    objs = []
    for src, o in [(cpp, name + '_Model.o'), (os.path.join(HERE, 'model_harness.cpp'), name + '_mh.o')]:
        out = os.path.join(workdir, o)
        r = run(['g++', '-c'] + flags + inc + [src, '-o', out])
        if r.returncode != 0:
            sys.exit('컴파일 실패 %s\n%s' % (src, r.stderr[-3000:]))
        objs.append(out)
    exe = os.path.join(workdir, name + '_model.exe')
    r = run(['g++'] + objs + ['-o', exe])
    if r.returncode != 0:
        sys.exit('링크 실패 %s' % name)
    return exe


def check_model_log(text):
    """보류 버퍼 규칙으로 기대 동작을 다시 계산해 기록과 맞는지 본다.
    규칙: 보류가 없으면 바로 전송, 실패하면 보류(최대 8칸), 가득 차면 버림(DROP),
    tick마다 보류된 명령을 앞에서부터 다시 전송하다 실패하면 멈춤.
    POST/DROP의 명령 값이 조작한 명령(또는 보류 버퍼 맨 앞 명령)과 같은지도 본다."""
    lines = [l.split()[1:] for l in text.splitlines() if l != 'END']
    i, pending, drops = 0, [], 0
    def expect(kind, cmd=None):
        nonlocal i
        if i >= len(lines) or lines[i][0] != kind:
            raise AssertionError('줄 %d: %s 기대, 실제 %s' % (i + 1, kind, lines[i] if i < len(lines) else '끝'))
        if cmd is not None and ('cmd=%s' % cmd) not in lines[i]:
            raise AssertionError('줄 %d: %s cmd=%s 기대, 실제 %s' % (i + 1, kind, cmd, lines[i]))
        i += 1
        return lines[i - 1]
    while i < len(lines):
        line = expect(lines[i][0])
        kind = line[0]
        if kind == 'CALL':
            cmd = line[1].split('=')[1]
            if not pending:
                if expect('POST', cmd)[-1] != 'ok=1':
                    pending.append(cmd)
            elif len(pending) < 8:
                pending.append(cmd)
            else:
                expect('DROP', cmd)
                drops += 1
        elif kind == 'TICK':
            while pending:
                if expect('POST', pending[0])[-1] == 'ok=1':
                    pending.pop(0)
                else:
                    break
        else:
            raise AssertionError('줄 %d: 예상 밖 %s' % (i, kind))
    return drops


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--base', default='f202da8', help='수정 전 기준 커밋')
    ap.add_argument('--new', default=None, help='수정 후 커밋(생략하면 작업 트리)')
    ap.add_argument('--seeds', type=int, default=200)
    ap.add_argument('--mutants', action='store_true')
    ap.add_argument('--keep', action='store_true', help='빌드 폴더를 지우지 않음')
    args = ap.parse_args()

    old_src = git_show(args.base, 'Core/Src/main.c')
    if args.new:
        new_src = git_show(args.new, 'Core/Src/main.c')
    else:
        with open(os.path.join(ROOT, 'Core/Src/main.c'), encoding='utf-8') as f:
            new_src = f.read()

    work = tempfile.mkdtemp(prefix='dash_equiv_')
    failed = False
    try:
        print('[1] 기본 설정 비교: %s vs %s' % (args.base, args.new or '작업 트리'))
        old_exe, missing = build(prepare(old_src), 'old', work)
        new_exe, _ = build(prepare(new_src), 'new', work)
        print('  링크용 빈 함수 %d개 (시험 경로에서 호출되지 않는 초기화/드라이버 함수)' % len(missing))
        result, stats = compare(old_exe, new_exe, MODES, args.seeds, allow_stale=True)
        if result:
            failed = True
            print('  차이 발견: mode=%s seed=%d line=%d\n    전: %s\n    후: %s' % result)

        print('[2] 고장 주입: 기존 DROP_SENSOR=1 vs 새 MASK=APP_HEALTH_SENSOR_BIT')
        old_drop, _ = build(prepare(old_src, 'sensor-old'), 'old_drop', work)
        new_drop, _ = build(prepare(new_src, 'APP_HEALTH_SENSOR_BIT'), 'new_drop', work)
        result, _ = compare(old_drop, new_drop, MODES, args.seeds, allow_stale=True)
        if result:
            failed = True
            print('  차이 발견: mode=%s seed=%d line=%d\n    전: %s\n    후: %s' % result)

        print('[3] 고장 주입: 새 MASK로 제어/경고 신호를 끊으면 그 신호만 빠지는지')
        for bit, flag in [('APP_HEALTH_CONTROL_BIT', 'FLAG_SET 0x02'), ('APP_HEALTH_WARNING_BIT', 'FLAG_SET 0x04')]:
            exe, _ = build(prepare(new_src, bit), 'new_' + bit, work)

            def drop_flag(a, b, flag=flag):
                a = '\n'.join(l for l in a.splitlines() if not l.endswith(flag)) + '\n'
                return a, b

            result, _ = compare(old_exe, exe, MODES, args.seeds, quiet=True, transform_new=drop_flag,
                                allow_stale=True)
            removed = sum(execute(new_exe, m, s).count(flag) for m in MODES for s in range(5))
            left = sum(execute(exe, m, s).count(flag) for m in MODES for s in range(5))
            if result or left != 0 or removed == 0:
                failed = True
                print('  %s: 실패 %s (남은 신호 %d)' % (bit, result, left))
            else:
                print('  %s: 해당 신호만 빠지고 나머지 기록은 같음 (시드 5개 기준 빠진 신호 %d회)' % (bit, removed))

        print('[4] GUI 모델: 버린 명령 로그 외에는 수정 전과 같은지, 버림이 규칙대로인지')
        old_model = build_model(git_show(args.base, 'TouchGFX/gui/src/model/Model.cpp'), 'old', work)
        if args.new:
            new_model_src = git_show(args.new, 'TouchGFX/gui/src/model/Model.cpp')
        else:
            with open(os.path.join(ROOT, 'TouchGFX/gui/src/model/Model.cpp'), encoding='utf-8') as f:
                new_model_src = f.read()
        new_model = build_model(new_model_src, 'new', work)
        total_drops = 0
        for seed in range(args.seeds):
            a = subprocess.run([old_model, str(seed)], capture_output=True, text=True).stdout
            b = subprocess.run([new_model, str(seed)], capture_output=True, text=True).stdout
            b_wo = '\n'.join(l for l in b.splitlines() if ' DROP ' not in l) + '\n'
            if a != b_wo:
                failed = True
                print('  시드 %d: 버림 로그 외 차이 %s' % (seed, first_diff(a, b_wo)))
                break
            try:
                total_drops += check_model_log(b)
            except AssertionError as e:
                failed = True
                print('  시드 %d: 규칙 불일치 %s' % (seed, e))
                break
        else:
            print('  시드 %d개 일치, 보류 버퍼가 가득 찬 상태의 명령만 DROP 로그 (총 %d회)' % (args.seeds, total_drops))

        print('[5] 의도한 동작 변경: 자동 해제 직전에 켠 방향지시등')
        for name, ok, desc in check_fixed_scenarios(old_exe, new_exe):
            if not ok:
                failed = True
            print('  %-6s %s %s' % (name, '통과' if ok else '실패', desc))

        print('[6] 시험이 밟은 경로(시드 %d개 합계)' % min(args.seeds, 20))
        for mode in MODES:
            c = summarize_events(new_exe, mode, min(args.seeds, 20))
            print('  %-8s %s' % (mode, ', '.join('%s=%d' % kv for kv in sorted(c.items()))))

        if args.mutants:
            print('[7] 일부러 넣은 버그를 잡는지 (시드 %d개)' % min(args.seeds, 50))
            for title, a, b in MUTANTS:
                src = prepare(new_src)
                if src.count(a) != 1:
                    failed = True
                    print('  %-28s 적용 위치를 찾지 못함 (%d곳)' % (title, src.count(a)))
                    continue
                exe, _ = build(src.replace(a, b), 'mut', work)
                # 늦은 해제는 무작위 입력에서 드물어 고정 시나리오(stale, normal)도 함께 비교한다.
                result, _ = compare(new_exe, exe, MODES + FIXED_MODES, min(args.seeds, 50), quiet=True)
                if result:
                    print('  %-28s 잡음 (mode=%s seed=%d line=%d)' % (title, result[0], result[1], result[2]))
                else:
                    failed = True
                    print('  %-28s 놓침' % title)

            # GUI 모델: 버린 명령 대신 보류 버퍼 맨 앞 명령을 보고하는 버그
            title = '버린 명령 값 잘못 보고(모델)'
            a = 'App_ReportDroppedCommand(static_cast<AppCommand>(command));'
            b = 'App_ReportDroppedCommand(static_cast<AppCommand>(pendingCommands[pendingCommandHead]));'
            if new_model_src.count(a) != 1:
                failed = True
                print('  %-28s 적용 위치를 찾지 못함' % title)
            else:
                mut_model = build_model(new_model_src.replace(a, b), 'mut', work)
                caught = None
                for seed in range(min(args.seeds, 50)):
                    out = subprocess.run([mut_model, str(seed)], capture_output=True, text=True).stdout
                    try:
                        check_model_log(out)
                    except AssertionError as e:
                        caught = (seed, str(e))
                        break
                if caught:
                    print('  %-28s 잡음 (model seed=%d)' % (title, caught[0]))
                else:
                    failed = True
                    print('  %-28s 놓침' % title)
    finally:
        if args.keep:
            print('빌드 폴더:', work)
        else:
            shutil.rmtree(work, ignore_errors=True)

    print('결과:', '실패' if failed else '통과')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    sys.exit(main())
