{ pkgs, layer }:
let
  notNeeded = pkgs.writeShellScriptBin "not-needed-by-a-native-game" "exit 1";
in
{
  nodes.machine = {
    hardware.graphics.enable = true;
    users.users.player.isNormalUser = true;
    environment.systemPackages = [
      layer
      pkgs.dbus
      pkgs.heroic-unwrapped
      pkgs.sqlite
      pkgs.vulkan-tools
      pkgs.weston
      (pkgs.faugus-launcher.override { umu-launcher = notNeeded; })
      (pkgs.lutris-unwrapped.override { libstrangle = notNeeded; })
    ];
    virtualisation = {
      cores = 4;
      memorySize = 4096;
      diskSize = 4096;
    };
  };

  testScript = ''
    machine.wait_for_unit("multi-user.target")
    status, said = machine.execute("su - player -c ${./start-switched-games.sh} 2>&1", timeout=1200)
    print(said)
    assert status == 0, "a launcher did not start its switched game"
  '';
}
