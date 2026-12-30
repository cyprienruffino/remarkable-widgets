# remarkable-widgets: the xovi extension (remarkable-widgets.so), with its core and the
# overlay's QML compiled in.
#
# For reNix (https://github.com/cyprienruffino/reNix), which calls it with
# callPackage: mkXochitlLibrary is reNix's builder of libraries loaded into
# xochitl, qtPkgs the nixpkgs with xochitl's Qt, and src this repo. Built as
# AppLoad is, without qmake: xovigen's glue, the QML through rcc, the
# headers through moc, and Qt's symbols left for xochitl's Qt to resolve.
{ lib, mkXochitlLibrary, fetchFromGitHub, python3, qtPkgs, src, ... }:

let
  # xovigen.py, which writes an extension's glue from its .xovi file
  xovi = fetchFromGitHub {
    owner = "asivery";
    repo = "xovi";
    rev = "v0.3.3";
    hash = "sha256-V+kydTDvxKQUC9dEA86cUG7WxSr66L6zwHy9LAWeOfU=";
  };
  qtTools = "${qtPkgs.buildPackages.qt6.qtbase}/libexec";
  inherit (qtPkgs.qt6) qtbase qtdeclarative;
  includes = map (dir: "-I${dir}") [
    "${qtbase}/include" "${qtbase}/include/QtCore" "${qtbase}/include/QtGui"
    "${qtdeclarative}/include" "${qtdeclarative}/include/QtQml"
  ];
in
mkXochitlLibrary {
  pname = "remarkable-widgets";
  version = "0.1.0";
  inherit src;
  nativeBuildInputs = [ python3 ];

  buildPhase = ''
    runHook preBuild
    # The QML's data, up to the code registering it (main.cpp does)
    ${qtTools}/rcc --no-compress -g cpp resources.qrc -o resources.full.cpp
    sed '/#ifdef _MSC_VER/,/#endif/d' resources.full.cpp | sed -n '/#ifdef/q;p' > xovi/resources.cpp
    (cd xovi && python3 ${xovi}/util/xovigen.py -o xovi.cpp -H xovi.h remarkable-widgets.xovi)
    ${qtTools}/moc core/remarkablewidgets.h -o core/moc_remarkablewidgets.cpp
    $CXX -std=c++17 -O2 -fPIC -shared -DQT_NO_DEBUG ${toString includes} -Icore -Ixovi \
      -o remarkable-widgets.so xovi/xovi.cpp xovi/main.cpp core/widgets.cpp core/pagefile.cpp core/remarkablewidgets.cpp core/moc_remarkablewidgets.cpp

    # Qt's symbols are left undefined on purpose; the extension's own would
    # only fail when xochitl loads it, crashing xochitl
    if $NM -D -C --undefined-only remarkable-widgets.so | grep remarkable_widgets; then
      echo "Undefined symbols of the extension's own" >&2
      exit 1
    fi

    runHook postBuild
  '';

  installPhase = ''
    runHook preInstall
    install -Dm644 remarkable-widgets.so $out/remarkable-widgets.so
    runHook postInstall
  '';

  meta.license = lib.licenses.mit;
}
