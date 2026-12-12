{ lib
, stdenv
, cmake
, pkg-config
, wayland
, wayland-protocols
, wayland-scanner
, cairo
, pango
, makeWrapper
, pipewire
}:

stdenv.mkDerivation (finalAttrs: {
  pname = "aymm";
  version = "0.1.5";

  src = lib.cleanSource ../.;

  nativeBuildInputs = [ cmake pkg-config wayland-scanner makeWrapper ];
  buildInputs = [ wayland wayland-protocols cairo pango ];

  doCheck = true;
  postInstall = ''
    wrapProgram "$out/bin/aymm" --suffix PATH : "${lib.makeBinPath [ pipewire ]}"
    substituteInPlace "$out/lib/systemd/user/aymm.service" \
      --replace-fail /usr/bin/aymm "$out/bin/aymm"
  '';

  meta = with lib; {
    description = "Wayland-native desktop pet that chases your cursor under Hyprland";
    license = licenses.cc-by-nc-40;
    platforms = platforms.linux;
    mainProgram = "aymm";
  };
})
