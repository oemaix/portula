# Import from the NixOS configuration.
# The rules file has to sort before 73-seat-late.rules. extraRules is
# written to 99-local.rules, which is after the uaccess builtin.
{ pkgs, ... }:
{
  services.udev.packages = [
    (pkgs.writeTextDir "lib/udev/rules.d/70-serial-uaccess.rules" (builtins.readFile ./serial.rules))
  ];
}
