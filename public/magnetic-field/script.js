var Module = { canvas: document.getElementById('canvas') };


// planet chooser logic
const planet_chooser = document.getElementById("planet-chooser");
function sync_planet() {
  Module._set_planet(planet_chooser.selectedIndex);
}
planet_chooser.addEventListener("change", sync_planet);

// simulation speed, in simulated seconds per real second.
// the slider goes 0..1 on a log scale: speed = MAX_SPEED^t,
// so t=0 is real time (1 s/s) and t=1 is MAX_SPEED.
const MAX_SPEED = 3 * 3600;     // 3 h/s, must match the check in main.c
const DEFAULT_SPEED = 1800;     // 30 min/s, matches sim_time_scale in main.c

const simspeed_slider = document.getElementById("simspeed");
simspeed_slider.value = Math.log(DEFAULT_SPEED) / Math.log(MAX_SPEED);

function slider_speed() {
  // .value is a string; valueAsNumber gives the float directly
  return Math.pow(MAX_SPEED, simspeed_slider.valueAsNumber);
}

function set_sim_speed() {
  Module._set_simulation_speed(slider_speed());
}
simspeed_slider.addEventListener("change", set_sim_speed);

// speed readout
const simspeed_value = document.getElementById("simspeed-value");
function show_sim_speed() {
  const s = slider_speed();
  if (s < 60) simspeed_value.textContent = `${Math.round(s)} s/s`;
  else if (s < 3600) simspeed_value.textContent = `${Math.round(s / 60)} min/s`;
  else simspeed_value.textContent = `${(s / 3600).toFixed(1)} h/s`;
}
// "input" fires while dragging, so the label follows the knob live
simspeed_slider.addEventListener("input", show_sim_speed);
show_sim_speed(); // initial text on page load

document.addEventListener("keyup", (e) => {
  if (e.key == "1") {
    Module._set_planet(0);
  } else if (e.key == "2") {
    Module._set_planet(1);
  } else if (e.key == "3") {
    Module._set_planet(2);
  } else if (e.key == "4") {
    Module._set_planet(3);
  }
});

show_lines_check = document.getElementById("show_field_lines");
document.addEventListener("change", () => {
  if (show_lines_check.checked) {
    Module._show_field_lines(true);
  } else {
    Module._show_field_lines(false);
  }
})
