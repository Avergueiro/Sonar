.pragma library

// Stable IDs, with explicit migration of retired themes.
var themes = [
  {
    "name": "Sonar (padrão)",
    "accent": "#B6F52A",
    "soft": "#51A97C",
    "edge": "#D9F3B0",
    "glow": "#ADF400",
    "base": "#080A0C",
    "text": "#EDF4E8",
    "muted": "#B9C7B0",
    "icon": "sonar-default-2026.png",
    "iconBounds": [0, 13, 711, 685],
    "ocean": "",
    "palette": [
      "#B6F52A",
      "#51A97C",
      "#D9F3B0",
      "#ADF400",
      "#0B100B"
    ],
    "lightSource": "none",
    "alignment": "left",
    "surface": "#181D20",
    "selection": "#252A21",
    "lite": true,
    "gradientTop": "#232A30",
    "gradientBottom": "#080A0C"
  },
  {
    "name": "Abyss",
    "accent": "#51CEDB",
    "soft": "#A7E4FF",
    "edge": "#CFF7F6",
    "glow": "#51CEDB",
    "base": "#091218",
    "text": "#EDF9FC",
    "muted": "#ACCBD6",
    "icon": "sonar-abyss-2026.png",
    "iconBounds": [0, 9, 691, 672],
    "ocean": "siren",
    "palette": [
      "#51CEDB",
      "#A7E4FF",
      "#CFF7F6",
      "#BDA1FF",
      "#091218"
    ],
    "lightSource": "surface",
    "alignment": "left"
  },
  {
    "name": "Maelstrom",
    "accent": "#9681F5",
    "soft": "#6A4CFF",
    "edge": "#C9B6FF",
    "glow": "#9681F5",
    "base": "#14111D",
    "text": "#F3EEFF",
    "muted": "#C5BCD9",
    "icon": "sonar-maelstrom-2026.png",
    "iconBounds": [0, 21, 708, 666],
    "ocean": "jellyfish",
    "palette": [
      "#9681F5",
      "#6A4CFF",
      "#C9B6FF",
      "#4028A7",
      "#14111D"
    ],
    "lightSource": "jellyfish",
    "alignment": "right",
    "hidden": true,
    "migrateTo": 7
  },
  {
    "name": "Sonar Lite",
    "accent": "#83B9C5",
    "soft": "#83B9C5",
    "edge": "#3A4047",
    "glow": "#83B9C5",
    "base": "#181A1D",
    "surface": "#25282C",
    "selection": "#3A4047",
    "text": "#F0F1F2",
    "muted": "#A5ABB3",
    "icon": "sonar-lite.png",
    "iconBounds": [77, 58, 377, 396],
    "ocean": "",
    "lite": true,
    "palette": [
      "#181A1D",
      "#25282C",
      "#3A4047",
      "#F0F1F2",
      "#A5ABB3",
      "#83B9C5"
    ],
    "lightSource": "none",
    "alignment": "left",
    "hidden": true
  },
  {
    "name": "Vortex Gold",
    "accent": "#FFD32A",
    "soft": "#CF8A29",
    "edge": "#FFF0B3",
    "glow": "#FFD32A",
    "base": "#14120A",
    "text": "#FFF7E7",
    "muted": "#D2C5A7",
    "icon": "sonar music player maelstrom neon mode ver2.png",
    "iconBounds": [0, 4, 1244, 1250],
    "ocean": "gold",
    "palette": [
      "#FFD32A",
      "#CF8A29",
      "#FFF0B3",
      "#E8AE45",
      "#14120A"
    ],
    "lightSource": "surface",
    "alignment": "left"
  },
  {
    "name": "Siren",
    "accent": "#CFF7F6",
    "soft": "#F7C6E7",
    "edge": "#A7E4FF",
    "glow": "#BDA1FF",
    "base": "#0E2A3A",
    "text": "#F1FBFF",
    "muted": "#C3DDEB",
    "icon": "sonar-siren.png",
    "iconBounds": [17, 19, 707, 679],
    "ocean": "siren",
    "palette": [
      "#CFF7F6",
      "#A7E4FF",
      "#BDA1FF",
      "#F7C6E7",
      "#0E2A3A"
    ],
    "lightSource": "surface",
    "alignment": "left"
  },
  {
    "name": "Coral",
    "accent": "#FF9BB0",
    "soft": "#FF6B8A",
    "edge": "#FFE0E9",
    "glow": "#C64D8B",
    "base": "#2A0F2E",
    "text": "#FFF0F5",
    "muted": "#E8BECE",
    "icon": "sonar-coral.png",
    "iconBounds": [0, 17, 724, 687],
    "ocean": "coral",
    "palette": [
      "#FFE0E9",
      "#FF9BB0",
      "#FF6B8A",
      "#C64D8B",
      "#2A0F2E"
    ],
    "lightSource": "surface",
    "alignment": "left"
  },
  {
    "name": "Jellyfish",
    "accent": "#9A7CFF",
    "soft": "#6A4CFF",
    "edge": "#C9B6FF",
    "glow": "#4028A7",
    "base": "#0A0B23",
    "text": "#F1EDFF",
    "muted": "#C9B6FF",
    "icon": "sonar-jellyfish.png",
    "iconBounds": [1, 21, 722, 679],
    "ocean": "jellyfish",
    "palette": [
      "#C9B6FF",
      "#9A7CFF",
      "#6A4CFF",
      "#4028A7",
      "#0A0B23"
    ],
    "lightSource": "jellyfish",
    "alignment": "right"
  }
];
function migrate(index){return index===2?7:index===3?0:index;}
function at(index){return themes[migrate(index)]||themes[0];}
function choices(){return themes.map((t,id)=>({id:id,name:t.name})).filter(t=>!themes[t.id].hidden).sort((a,b)=>a.name.localeCompare(b.name));}
