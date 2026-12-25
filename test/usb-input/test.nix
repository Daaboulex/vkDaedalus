{
  layer,
  helpers,
  nixosTests,
}:
{ pkgs, lib, ... }:
let
  lavapipe = "/run/opengl-driver/share/vulkan/icd.d/lvp_icd.${pkgs.stdenv.hostPlatform.parsed.cpu.name}.json";
  game = pkgs.writeShellScript "game-with-the-overlay" ''
    mkdir -p "$HOME/.config/vkdaedalus"
    printf 'effects = cas\nenableOnLaunch = True\n' >"$HOME/.config/vkdaedalus/vkdaedalus.conf"
    printf 'overlayKey = F9\n' >"$HOME/.config/vkdaedalus/settings.conf"
    exec env VK_DRIVER_FILES=${lavapipe} VKDAEDALUS_LOG_LEVEL=trace VKDAEDALUS_LAUNCH_NOTICE=never VKDAEDALUS_UI_MAP=/tmp/game.map \
      ${layer}/bin/vkdaedalus-run "$@" >/tmp/game.stdout 2>/tmp/game.log
  '';
  swayConfig = pkgs.writeText "sway-config" ''
    default_border none
    input type:pointer {
      accel_profile flat
      pointer_accel 0
    }
    exec ${game} ${helpers}/bin/wayland-input-probe 100000
  '';
  seat =
    { ... }:
    {
      imports = [ "${nixosTests}/common/user-account.nix" ];
      hardware.graphics.enable = true;
      environment.systemPackages = [ layer ];
      boot.kernelParams = lib.mkIf pkgs.stdenv.hostPlatform.isx86 [
        "i8042.nokbd"
        "i8042.noaux"
      ];
      virtualisation = {
        cores = 2;
        memorySize = 2048;
        qemu.options = lib.optional pkgs.stdenv.hostPlatform.isx86 "-vga none -device virtio-gpu-pci" ++ [
          "-device qemu-xhci,id=seat"
          "-device usb-kbd,bus=seat.0"
          "-device usb-mouse,bus=seat.0"
        ];
      };
    };
in
{
  name = "usb-input-reaches-a-real-seat";

  nodes.wayland =
    { ... }:
    {
      imports = [ seat ];
      services.getty.autologinUser = "alice";
      programs.sway.enable = true;
      environment.variables.WLR_RENDERER = "pixman";
      programs.bash.loginShellInit = ''
        if [ "$(tty)" = /dev/tty1 ]; then
          exec sway --config ${swayConfig} >/tmp/session.log 2>&1
        fi
      '';
    };

  nodes.x11 =
    { ... }:
    {
      imports = [
        seat
        "${nixosTests}/common/x11.nix"
      ];
      test-support.displayManager.auto.user = "alice";
      services.libinput.mouse = {
        accelProfile = "flat";
        accelSpeed = "0";
      };
      services.xserver.displayManager.sessionCommands = ''
        ${game} ${helpers}/bin/x11-input-probe 100000 recenter >/tmp/session.log 2>&1 &
      '';
    };

  testScript = ''
    import time
    from typing import cast

    LOG = "/tmp/game.log"
    MAP = "/tmp/game.map"


    def send(machine, *events):
        machine.qmp_client.send("input-send-event", cast(dict[str, str], {"events": list(events)}))


    def key(name, down):
        return {"type": "key", "data": {"down": down, "key": {"type": "qcode", "data": name}}}


    def button(down):
        return {"type": "btn", "data": {"down": down, "button": "left"}}


    def move(x, y):
        return [{"type": "rel", "data": {"axis": "x", "value": x}}, {"type": "rel", "data": {"axis": "y", "value": y}}]


    def lines(machine, pattern, count):
        machine.wait_until_succeeds(f"[ \"$(grep -c -- '{pattern}' {LOG})\" -ge {count} ]", timeout=300)


    def presents(machine):
        return int(machine.succeed(f"grep -c 'present cycle' {LOG} || true"))


    def overlay_draws(machine, frames):
        drawn = "awk 'NR == 1 { print $2 }' " + MAP
        machine.wait_until_succeeds(f"[ \"$({drawn})\" -ge {int(machine.succeed(drawn)) + frames} ]", timeout=300)


    def seat_has(machine, device):
        nodes = "$(awk -v RS= '/" + device + "/' /proc/bus/input/devices | grep -o 'event[0-9]*')"
        machine.wait_until_succeeds(
            "for node in " + nodes + '; do for fd in $(find /proc/[0-9]*/fd -lname "/dev/input/$node" 2>/dev/null); do '
            'pid=''${fd#/proc/}; case "$(cat "/proc/''${pid%%/*}/comm" 2>/dev/null)" in systemd-logind|systemd-udevd|"") ;; *) exit 0 ;; esac; '
            "done; done; exit 1",
            timeout=300,
        )


    def hold_until(machine, name, pattern):
        send(machine, key(name, True))
        lines(machine, pattern, 1)
        send(machine, key(name, False))
        lines(machine, "present cycle", presents(machine) + 2)


    def tap(machine, name):
        send(machine, key(name, True))
        time.sleep(0.1)
        send(machine, key(name, False))
        time.sleep(0.1)


    def click(machine):
        send(machine, button(True))
        time.sleep(0.1)
        send(machine, button(False))


    def overlay_holds_the_games_input(machine, probe, window, ready, own_line, kinds):
        machine.succeed("grep -q 'QEMU USB Keyboard' /proc/bus/input/devices")
        machine.succeed("grep -q 'QEMU USB Mouse' /proc/bus/input/devices")
        machine.fail("grep 'Phys=isa' /proc/bus/input/devices")
        seat_has(machine, "QEMU USB Keyboard")
        seat_has(machine, "QEMU USB Mouse")
        lines(machine, f"{probe}: {ready}", 1)
        lines(machine, "present cycle", 30)
        lines(machine, f"recorded this run: {probe}, window system {window}$", 1)
        hold_until(machine, "f9", "overlay opened")
        overlay_draws(machine, 2)
        machine.succeed(f"head -1 {MAP} >{LOG}.mouse-before")
        send(machine, *move(30, 30))
        overlay_draws(machine, 2)
        machine.succeed(f"head -1 {MAP} >{LOG}.mouse-after")
        tap(machine, "a")
        click(machine)
        overlay_draws(machine, 2)
        hold_until(machine, "f9", "overlay closed")
        tap(machine, "b")
        send(machine, *move(30, 30))
        click(machine)
        lines(machine, "present cycle", presents(machine) + 3)
        asked = " ".join(f"'{kind}'" for kind in kinds)
        print(machine.succeed(f"${helpers}/bin/held-input-verdict {LOG} {probe} '{own_line}' {asked}"))
        machine.succeed(f"pgrep -f {probe}")


    start_all()
    cases = [
        (wayland, "wayland-input-probe", "wayland", "keyboard entered", "", ["key press", "button press", "motion", "relative motion"]),
        (
            x11,
            "x11-input-probe",
            "x11",
            "holds the pointer",
            "x11-input-probe: motion 320 240",
            ["key press", "button press", "motion", "raw motion", "raw button press", "raw key press", "pointer moved"],
        ),
    ]
    failed = []
    for machine, probe, window, ready, own_line, kinds in cases:
        try:
            overlay_holds_the_games_input(machine, probe, window, ready, own_line, kinds)
        except Exception as problem:
            print(machine.execute(f"tail -n 40 /tmp/session.log /tmp/game.stdout {LOG}; for s in /run/user/1000/sway-ipc.*.sock; do SWAYSOCK=$s swaymsg -t get_outputs; done")[1])
            failed.append(f"{machine.name}: {problem}")
    assert not failed, "\n".join(failed)
  '';
}
