{ lib
, stdenv
, cmake
, pkg-config
, wayland
, wayland-protocols
, wayland-scanner
, glib
, cairo
, pango
, makeWrapper
, pipewire
}:

stdenv.mkDerivation (finalAttrs: {
  pname = "aymm";
  version = "0.2.0";

  src = lib.cleanSource ../.;

  nativeBuildInputs = [ cmake pkg-config wayland-scanner makeWrapper ];
  buildInputs = [ wayland wayland-protocols glib cairo pango ];

  doCheck = true;
  postInstall = ''
    wrapProgram "$out/bin/aymm" --suffix PATH : "${lib.makeBinPath [ pipewire ]}"
  '';

  meta = with lib; {
    description = "Wayland-native desktop pet that chases your cursor";
    license = licenses.cc-by-nc-40;
    platforms = platforms.linux;
    mainProgram = "aymm";
  };
})
