{
  "geode": "6.1.0",
  "gd": { "win": "2.2091", "android": "2.2091", "mac": "2.2091", "ios": "2.2091" },
  "id": "jadentastics.gore-death",
  "name": "Gore Death",
  "version": "v1.0.0",
  "developer": "JadenTastics",
  "description": "Deaths burst into blood, chunks and splatter.",
  "settings": {
    "enabled": { "name": "Enable Gore", "type": "bool", "default": true },
    "gore-amount": { "name": "Gore Amount", "type": "float", "default": 1.0, "min": 0.25, "max": 3.0, "control": { "slider": true } },
    "blood-color": { "name": "Blood Color", "type": "color", "default": "#A00008" },
    "chunks": { "name": "Flying Chunks", "type": "bool", "default": true },
    "stains": { "name": "Lasting Stains", "description": "Blood stays between attempts until you leave the level.", "type": "bool", "default": true },
    "flash": { "name": "Red Screen Flash", "description": "Turn off if you are sensitive to flashing.", "type": "bool", "default": true }
  }
}
