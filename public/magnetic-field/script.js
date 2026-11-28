var Module = { canvas: document.getElementById('canvas') };


// planet chooser logic
const planet_chooser = document.getElementById("planet-chooser");
function sync_planet() {
  Module._set_planet(planet_chooser.selectedIndex);
}
planet_chooser.addEventListener("change", sync_planet);
