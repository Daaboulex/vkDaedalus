{
  layer,
  launchers,
}:
{ pkgs, ... }:
{
  name = "launchers-start-switched-games";

  nodes.machine = {
    hardware.graphics.enable = true;
    users.users.player.isNormalUser = true;
    environment.systemPackages = [
      layer
      pkgs.dbus
      pkgs.sqlite
      pkgs.vulkan-tools
      pkgs.weston
    ]
    ++ launchers;
    virtualisation = {
      cores = 4;
      memorySize = 4096;
      diskSize = 4096;
    };
  };

  testScript = ''
    machine.wait_for_unit("multi-user.target")
    status, said = machine.execute("su - player -c ${./start-switched-games.sh} 2>&1", timeout=900)
    print(said)
    assert status == 0, "a launcher did not start its switched game"
  '';
}
