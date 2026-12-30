// AUTO-GENERATED page template. See src/web/web.cpp (handleRoot/streamTemplate).
// Redesigned "paper docs" config portal (master-detail layout).
//
// Three PROGMEM blobs:
//   PAGE_HTML  - markup + %TOKEN% placeholders, streamed/substituted by handleRoot().
//   PORTAL_CSS - styles, served verbatim from /portal.css (no tokens, long cache).
//   PORTAL_JS  - interactions, served verbatim from /portal.js (no tokens, long cache).
//
// Keeping CSS/JS on their own cacheable routes leaves PAGE_HTML small so peak
// heap during the token-substituted render stays low on the ESP32-C3.
#pragma once
#include <Arduino.h>

// ============================================================================
//  PAGE_HTML - the only document with %TOKEN% placeholders (resolvePlaceholder).
// ============================================================================
static const char PAGE_HTML[] PROGMEM = R"PAGE(<!doctype html>
<html lang="en" data-accent="green" data-mode="light">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>SmallOLED - Config Portal v%VER%</title>
<meta name="theme-color" content="#f4f0e7">
<script>(function(){try{var a=localStorage.getItem('soled_accent');if(a)document.documentElement.setAttribute('data-accent',a);var m=localStorage.getItem('soled_mode');if(m){document.documentElement.setAttribute('data-mode',m);var mt=document.querySelector('meta[name=theme-color]');if(mt)mt.setAttribute('content',m==='dark'?'#161512':'#f4f0e7');}}catch(e){}})();</script>
<link rel="stylesheet" href="/portal.css?v=%ASSETVER%">
</head>
<body>
<div class="app">

<header class="topbar">
  <button type="button" class="hamburger" id="navToggle" aria-label="Toggle navigation" aria-expanded="false"><span></span></button>
  <div class="tb-brand">
    <span class="brand-mark" aria-hidden="true"></span>
    <span class="tb-name">SmallOLED</span>
    <span class="tb-ver">v%VER%</span>
    <button type="button" class="tb-new" id="tbNew" hidden></button>
  </div>
  <span class="tb-sep" aria-hidden="true"></span>
  <span class="tb-crumb" id="crumb">Clock</span>
  <div class="tb-right">
    <div class="acc-pick" role="group" aria-label="Accent colour">
      <span class="lab">Accent</span>
      <button type="button" class="acc-sw on" data-acc="green" title="Green" aria-label="Green accent"><i></i></button>
      <button type="button" class="acc-sw" data-acc="amber" title="Amber" aria-label="Amber accent"><i></i></button>
    </div>
    <div class="mode-toggle" role="group" aria-label="Colour mode">
      <button type="button" data-mode="light" class="on"><span class="ic"></span>Light</button>
      <button type="button" data-mode="dark"><span class="ic"></span>Dark</button>
    </div>
  </div>
</header>

<div class="workspace">

  <div class="nav-scrim" id="navScrim" aria-hidden="true"></div>
  <aside class="sidebar">
    <nav aria-label="Sections">
      <div class="nav-group">
        <div class="nav-label">Configuration</div>
        <button type="button" class="nav-item active" data-nav="clock">Clock</button>
        <button type="button" class="nav-item" data-nav="display">Display</button>
        <button type="button" class="nav-item" data-nav="ha">Home Assistant</button>
      </div>
      <div class="nav-group">
        <div class="nav-label">Network</div>
        <button type="button" class="nav-item" data-nav="network">Network</button>
        <button type="button" class="nav-item" data-nav="timezone">Timezone</button>
      </div>
      <div class="nav-group">
        <div class="nav-label">System</div>
        <button type="button" class="nav-item" data-nav="firmware">Maintenance</button>
      </div>
    </nav>

    <div class="sidebar-spacer"></div>

    <div class="status-block">
      <div class="rail-label">Device status</div>
      <div class="status-readout" id="statusReadout">
        <div class="sr-head">
          <span class="sr-led online" id="srLed"></span>
          <span class="sr-title" id="srTitle">connecting...</span>
        </div>
        <dl class="sr-rows">
          <div class="sr-row"><dt>ip</dt><dd id="srIp">%IP%</dd></div>
          <div class="sr-row"><dt>host</dt><dd><span id="srHost">%V_DEVICENAME%</span>.local</dd></div>
          <div class="sr-row"><dt>uptime</dt><dd id="srUptime">--</dd></div>
          <div class="sr-row"><dt>rssi</dt><dd id="srRssi">--</dd></div>
        </dl>
      </div>
    </div>

    <div class="about">
      <span class="line">SmallOLED PC-Monitor &middot; <b>v%VER%</b></span>
      <a href="https://github.com/quantumicrowave/SmallOLED-PCMonitor" target="_blank" rel="noopener"><span class="gh" aria-hidden="true"></span>github.com/quantumicrowave</a>
      <span class="line">Based on <a href="https://github.com/Keralots/SmallOLED-PCMonitor" target="_blank" rel="noopener" style="display:inline">Keralots/SmallOLED-PCMonitor</a></span>
    </div>
  </aside>

  <main class="content">
    <div class="content-inner">
      <form id="cfgForm" action="/save" method="POST">

        <!-- CLOCK -->
        <section class="page active" data-page="clock">
          <div class="page-header">
            <h1 class="page-h1">Clock</h1>
            <p class="page-lede">Pick the clock on the display, and how the time and date are formatted.</p>
          </div>

          <div class="card">
            <h2 class="card-title">Clock style</h2>
            <div class="field">
              <label class="field-label" for="clockStyle">Clock style</label>
              <div class="select-wrap">
                <select name="clockStyle" id="clockStyle">
                  <option value="0" %SEL_CLOCKSTYLE_0%>Mario Animation</option>
                  <option value="1" %SEL_CLOCKSTYLE_1%>Standard Clock</option>
                  <option value="2" %SEL_CLOCKSTYLE_2%>Large Clock</option>
                  <option value="3" %SEL_CLOCKSTYLE_3%>Space Invaders</option>
                  <option value="5" %SEL_CLOCKSTYLE_5%>Arkanoid</option>
                  <option value="6" %SEL_CLOCKSTYLE_6%>Pac-Man Clock</option>
                  <option value="7" %SEL_CLOCKSTYLE_7%>Snake</option>
                  <option value="8" %SEL_CLOCKSTYLE_8%>Tetris</option>
                  <option value="10" %SEL_CLOCKSTYLE_10%>Asteroids</option>
                  <option value="11" %SEL_CLOCKSTYLE_11%>Dino Runner</option>
                  <option value="30" %SEL_CLOCKSTYLE_30%>Room</option>
                  <option value="14" %SEL_CLOCKSTYLE_14%>Weather</option>
                  <option value="16" %SEL_CLOCKSTYLE_16%>TRON</option>
                  <option value="18" %SEL_CLOCKSTYLE_18%>Game of Life</option>
                  <option value="19" %SEL_CLOCKSTYLE_19%>Dragon Ball</option>
                  <option value="9" %SEL_CLOCKSTYLE_9%>Custom rotation</option>
                </select>
              </div>
            </div>

            <div class="subcard" id="cycleSettings" style="display:none">
              <h3>Clock rotation</h3>
              <p class="field-hint">Enable clocks, move them into order, and set seconds per clock (5-3600). <strong>Readings</strong> adds the room temperature and humidity to a clock.</p>
              <input type="hidden" id="cycleConfig" name="cycleConfig" value="%V_CYCLECONFIG%">
              <div id="cycleRows"></div>
            </div>

            <!-- Standard, Large, Room -->
            <div class="subcard" id="standardSettings" style="display:none">
              %READINGS_1%
            </div>
            <div class="subcard" id="largeSettings" style="display:none">
              %READINGS_2%
            </div>
            <div class="subcard" id="roomSettings" style="display:none">
              <p class="field-hint" style="margin:0">Temperature and humidity of the room, with the time and date above them. The sensors are set on the Home Assistant page.</p>
            </div>

            <!-- Mario -->
            <div class="subcard" id="marioSettings" style="display:%DSP_CLOCKSTYLE_0%">
              <div class="grid-2">
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="marioBounceHeight">Bounce height</label>
                  <div class="range-row">
                    <input type="range" name="marioBounceHeight" id="marioBounceHeight" min="10" max="50" step="5" value="%V_MARIOBOUNCEHEIGHT%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="marioBounceHeight">%F_MARIOBOUNCEHEIGHT%</span>
                  </div>
                  <p class="field-hint">How high digits bounce when Mario hits them. Default 3.5.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="marioBounceSpeed">Fall speed</label>
                  <div class="range-row">
                    <input type="range" name="marioBounceSpeed" id="marioBounceSpeed" min="2" max="15" step="1" value="%V_MARIOBOUNCESPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="marioBounceSpeed">%F_MARIOBOUNCESPEED%</span>
                  </div>
                  <p class="field-hint">How fast digits fall back down. Higher is faster. Default 0.6.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="marioWalkSpeed">Walk speed</label>
                  <div class="range-row">
                    <input type="range" name="marioWalkSpeed" id="marioWalkSpeed" min="15" max="35" step="1" value="%V_MARIOWALKSPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="marioWalkSpeed">%F_MARIOWALKSPEED%</span>
                  </div>
                  <p class="field-hint">How fast Mario walks. Higher is faster. Default 2.0.</p>
                </div>
              </div>
              <label class="check-row standalone" style="margin-top:16px">
                <input type="checkbox" name="marioSmoothAnimation" id="marioSmoothAnimation" %CHK_MARIOSMOOTHANIMATION%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Smooth animation</strong><span class="ct-hint">4-frame walk cycle for a smoother stride. Default off.</span></span>
              </label>
              <label class="check-row standalone" style="margin-top:12px">
                <input type="checkbox" name="marioIdleEncounters" id="marioIdleEncounters" %CHK_MARIOIDLEENCOUNTERS%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Idle encounters</strong><span class="ct-hint">Goombas and Spinies appear between minute changes for Mario to defeat. Default off.</span></span>
              </label>
              <div id="marioEncFields" style="display:%DSP_MARIOIDLEENCOUNTERS%">
                <div class="grid-2" style="margin-top:14px">
                  <div class="field" style="margin-bottom:0">
                    <label class="field-label" for="marioEncounterFreq">Encounter frequency</label>
                    <div class="select-wrap">
                      <select name="marioEncounterFreq" id="marioEncounterFreq">
                        <option value="0" %SEL_MARIOENCOUNTERFREQ_0%>Rare (25-35s)</option>
                        <option value="1" %SEL_MARIOENCOUNTERFREQ_1%>Normal (15-25s)</option>
                        <option value="2" %SEL_MARIOENCOUNTERFREQ_2%>Frequent (8-15s)</option>
                        <option value="3" %SEL_MARIOENCOUNTERFREQ_3%>Chaotic (2-5s)</option>
                      </select>
                    </div>
                  </div>
                  <div class="field" style="margin-bottom:0">
                    <label class="field-label" for="marioEncounterSpeed">Encounter speed</label>
                    <div class="select-wrap">
                      <select name="marioEncounterSpeed" id="marioEncounterSpeed">
                        <option value="0" %SEL_MARIOENCOUNTERSPEED_0%>Slow</option>
                        <option value="1" %SEL_MARIOENCOUNTERSPEED_1%>Normal</option>
                        <option value="2" %SEL_MARIOENCOUNTERSPEED_2%>Fast</option>
                      </select>
                    </div>
                  </div>
                </div>
              </div>
              %READINGS_0%
            </div>

            <!-- Space Invaders / Ship (styles 3 + 4) -->
            <div class="subcard" id="spaceSettings" style="display:%DSP_CLOCKSTYLE_34%">
              <div class="field">
                <label class="field-label" for="spaceCharacterType">Character type</label>
                <div class="select-wrap">
                  <select name="spaceCharacterType" id="spaceCharacterType">
                    <option value="0" %SEL_SPACECHARACTERTYPE_0%>Space Invader</option>
                    <option value="1" %SEL_SPACECHARACTERTYPE_1%>Space Ship (default)</option>
                  </select>
                </div>
                  <p class="field-hint">The character that patrols and attacks the digits.</p>
              </div>
              <div class="grid-2">
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="spacePatrolSpeed">Patrol speed</label>
                  <div class="range-row">
                    <input type="range" name="spacePatrolSpeed" id="spacePatrolSpeed" min="2" max="15" step="1" value="%V_SPACEPATROLSPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="spacePatrolSpeed">%F_SPACEPATROLSPEED%</span>
                  </div>
                  <p class="field-hint">How fast the character drifts during patrol. Default 0.5.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="spaceAttackSpeed">Attack speed</label>
                  <div class="range-row">
                    <input type="range" name="spaceAttackSpeed" id="spaceAttackSpeed" min="10" max="40" step="5" value="%V_SPACEATTACKSPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="spaceAttackSpeed">%F_SPACEATTACKSPEED%</span>
                  </div>
                  <p class="field-hint">How fast it slides to attack position. Default 2.5.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="spaceLaserSpeed">Laser speed</label>
                  <div class="range-row">
                    <input type="range" name="spaceLaserSpeed" id="spaceLaserSpeed" min="20" max="80" step="5" value="%V_SPACELASERSPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="spaceLaserSpeed">%F_SPACELASERSPEED%</span>
                  </div>
                  <p class="field-hint">How fast the laser extends downward. Default 4.0.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="spaceExplosionGravity">Explosion intensity</label>
                  <div class="range-row">
                    <input type="range" name="spaceExplosionGravity" id="spaceExplosionGravity" min="3" max="10" step="1" value="%V_SPACEEXPLOSIONGRAVITY%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="spaceExplosionGravity">%F_SPACEEXPLOSIONGRAVITY%</span>
                  </div>
                  <p class="field-hint">Fragment gravity - how fast debris falls. Default 0.5.</p>
                </div>
              </div>
              %READINGS_3%
            </div>

            <!-- Arkanoid (style 5) -->
            <div class="subcard" id="pongSettings" style="display:%DSP_CLOCKSTYLE_5%">
              <div class="grid-2">
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="pongBallSpeed">Ball speed</label>
                  <div class="range-row">
                    <input type="range" name="pongBallSpeed" id="pongBallSpeed" min="16" max="30" step="1" value="%V_PONGBALLSPEED%">
                    <span class="range-val" data-for="pongBallSpeed">%V_PONGBALLSPEED%</span>
                  </div>
                  <p class="field-hint">How fast the ball moves. Default 18.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="pongBounceStrength">Bounce strength</label>
                  <div class="range-row">
                    <input type="range" name="pongBounceStrength" id="pongBounceStrength" min="1" max="8" step="1" value="%V_PONGBOUNCESTRENGTH%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="pongBounceStrength">%F_PONGBOUNCESTRENGTH%</span>
                  </div>
                  <p class="field-hint">How much digits wobble when hit. Default 0.3.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="pongBounceDamping">Bounce damping</label>
                  <div class="range-row">
                    <input type="range" name="pongBounceDamping" id="pongBounceDamping" min="50" max="95" step="5" value="%V_PONGBOUNCEDAMPING%" data-div="100" data-fixed="2">
                    <span class="range-val" data-for="pongBounceDamping">%F2_PONGBOUNCEDAMPING%</span>
                  </div>
                  <p class="field-hint">How quickly the wobble stops. Default 0.85.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="pongPaddleWidth">Paddle width</label>
                  <div class="range-row">
                    <input type="range" name="pongPaddleWidth" id="pongPaddleWidth" min="10" max="40" step="2" value="%V_PONGPADDLEWIDTH%" data-suffix="px">
                    <span class="range-val" data-for="pongPaddleWidth">%V_PONGPADDLEWIDTH%px</span>
                  </div>
                  <p class="field-hint">Paddle size. Narrower is harder. Default 20px.</p>
                </div>
              </div>
              <label class="check-row standalone" style="margin-top:16px">
                <input type="checkbox" name="pongHorizontalBounce" id="pongHorizontalBounce" %CHK_PONGHORIZONTALBOUNCE%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Horizontal digit bounce</strong><span class="ct-hint">Digits bounce sideways when hit from the side. Default on.</span></span>
              </label>
              %READINGS_5%
            </div>

            <!-- Pac-Man (style 6) -->
            <div class="subcard" id="pacmanSettings" style="display:%DSP_CLOCKSTYLE_6%">
              <div class="grid-2">
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="pacmanSpeed">Patrol speed</label>
                  <div class="range-row">
                    <input type="range" name="pacmanSpeed" id="pacmanSpeed" min="5" max="30" step="1" value="%V_PACMANSPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="pacmanSpeed">%F_PACMANSPEED%</span>
                  </div>
                  <p class="field-hint">Patrol speed at the bottom. Default 1.0 px/frame.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="pacmanEatingSpeed">Eating speed</label>
                  <div class="range-row">
                    <input type="range" name="pacmanEatingSpeed" id="pacmanEatingSpeed" min="10" max="50" step="1" value="%V_PACMANEATINGSPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="pacmanEatingSpeed">%F_PACMANEATINGSPEED%</span>
                  </div>
                  <p class="field-hint">How fast Pac-Man eats digits. Default 2.0 px/frame.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="pacmanMouthSpeed">Mouth speed</label>
                  <div class="range-row">
                    <input type="range" name="pacmanMouthSpeed" id="pacmanMouthSpeed" min="5" max="20" step="1" value="%V_PACMANMOUTHSPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="pacmanMouthSpeed">%F_PACMANMOUTHSPEED%</span>
                  </div>
                  <p class="field-hint">Mouth open/close rate (waka-waka). Default 1.0 Hz.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="pacmanPelletCount">Pellets</label>
                  <div class="range-row">
                    <input type="range" name="pacmanPelletCount" id="pacmanPelletCount" min="0" max="20" step="1" value="%V_PACMANPELLETCOUNT%">
                    <span class="range-val" data-for="pacmanPelletCount">%V_PACMANPELLETCOUNT%</span>
                  </div>
                  <p class="field-hint">Pellets shown during patrol. Default 8.</p>
                </div>
              </div>
              <label class="check-row standalone" style="margin-top:16px">
                <input type="checkbox" name="pacmanPelletRandomSpacing" id="pacmanPelletRandomSpacing" %CHK_PACMANPELLETRANDOMSPACING%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Randomize pellet spacing</strong><span class="ct-hint">Pellets appear at random positions during patrol. Default on.</span></span>
              </label>
              <label class="check-row standalone" style="margin-top:12px">
                <input type="checkbox" name="pacmanBounceEnabled" id="pacmanBounceEnabled" %CHK_PACMANBOUNCEENABLED%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Digit bounce</strong><span class="ct-hint">New digits bounce into place after being eaten. Default on.</span></span>
              </label>
              %READINGS_6%
            </div>

            <!-- Snake (style 7) -->
            <div class="subcard" id="snakeSettings" style="display:%DSP_CLOCKSTYLE_7%">
              <div class="grid-2">
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="snakeSpeed">Speed</label>
                  <div class="range-row">
                    <input type="range" name="snakeSpeed" id="snakeSpeed" min="5" max="30" step="1" value="%V_SNAKESPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="snakeSpeed">%F_SNAKESPEED%</span>
                  </div>
                  <p class="field-hint">How fast the snake slithers. Default 1.2 px/frame.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="snakeLength">Starting length</label>
                  <div class="range-row">
                    <input type="range" name="snakeLength" id="snakeLength" min="4" max="12" step="1" value="%V_SNAKELENGTH%">
                    <span class="range-val" data-for="snakeLength">%V_SNAKELENGTH%</span>
                  </div>
                  <p class="field-hint">Body length at start; grows as it eats. Default 8.</p>
                </div>
              </div>
              <label class="check-row standalone" style="margin-top:16px">
                <input type="checkbox" name="snakeWallBorder" id="snakeWallBorder" %CHK_SNAKEWALLBORDER%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Arena border</strong><span class="ct-hint">Draw a Nokia-style frame around the playfield. Default off.</span></span>
              </label>
              <label class="check-row standalone" style="margin-top:12px">
                <input type="checkbox" name="snakeShowDate" id="snakeShowDate" %CHK_SNAKESHOWDATE%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Show date</strong><span class="ct-hint">Off gives the snake the whole screen and centres the clock. Default off.</span></span>
              </label>
              %READINGS_7%
            </div>

            <!-- Tetris (style 8) -->
            <div class="subcard" id="tetrisSettings" style="display:%DSP_CLOCKSTYLE_8%">
              <div class="grid-2">
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="tetrisFallSpeed">Slab drop speed</label>
                  <div class="range-row">
                    <input type="range" name="tetrisFallSpeed" id="tetrisFallSpeed" min="5" max="30" step="1" value="%V_TETRISFALLSPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="tetrisFallSpeed">%F_TETRISFALLSPEED%</span>
                  </div>
                  <p class="field-hint">Slab drop-in speed (Drop-in Slabs). Default 1.2.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="tetrisDotSpeed">Dot fall speed</label>
                  <div class="range-row">
                    <input type="range" name="tetrisDotSpeed" id="tetrisDotSpeed" min="5" max="30" step="1" value="%V_TETRISDOTSPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="tetrisDotSpeed">%F_TETRISDOTSPEED%</span>
                  </div>
                  <p class="field-hint">Falling-dot speed. Lower is slower. Default 1.2.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="tetrisBlockStyle">Block style</label>
                  <div class="select-wrap">
                    <select name="tetrisBlockStyle" id="tetrisBlockStyle">
                      <option value="0" %SEL_TETRISBLOCKSTYLE_0%>LCD Grid (gaps)</option>
                      <option value="1" %SEL_TETRISBLOCKSTYLE_1%>Solid Blocks</option>
                    </select>
                  </div>
                  <p class="field-hint">Look of the digit blocks. Default LCD Grid.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="tetrisAnimStyle">Change animation</label>
                  <div class="select-wrap">
                    <select name="tetrisAnimStyle" id="tetrisAnimStyle">
                      <option value="0" %SEL_TETRISANIMSTYLE_0%>Drop-in Slabs</option>
                      <option value="1" %SEL_TETRISANIMSTYLE_1%>Falling Dots</option>
                    </select>
                  </div>
                  <p class="field-hint">How a digit rebuilds on change. Default Falling Dots.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="tetrisDotOrder">Dot build order</label>
                  <div class="select-wrap">
                    <select name="tetrisDotOrder" id="tetrisDotOrder">
                      <option value="0" %SEL_TETRISDOTORDER_0%>Bottom-up</option>
                      <option value="1" %SEL_TETRISDOTORDER_1%>Random</option>
                    </select>
                  </div>
                  <p class="field-hint">How dots fill in to form the digit. Default Bottom-up.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="tetrisDatePosition">Date position</label>
                  <div class="select-wrap">
                    <select name="tetrisDatePosition" id="tetrisDatePosition">
                      <option value="0" %SEL_TETRISDATEPOSITION_0%>Top</option>
                      <option value="1" %SEL_TETRISDATEPOSITION_1%>Bottom</option>
                    </select>
                  </div>
                </div>
              </div>
              <label class="check-row standalone" style="margin-top:16px">
                <input type="checkbox" name="tetrisIdleTumble" id="tetrisIdleTumble" %CHK_TETRISIDLETUMBLE%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Block game</strong><span class="ct-hint">Auto-playing Tetris fills the bottom while idle (forces a centred, dateless clock). Default on.</span></span>
              </label>
              <label class="check-row standalone" style="margin-top:12px">
                <input type="checkbox" name="tetrisSmoothGame" id="tetrisSmoothGame" %CHK_TETRISSMOOTHGAME%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Smooth play</strong><span class="ct-hint">Block game plays near-perfectly so rows stay flat and lines clear cleanly. Default off.</span></span>
              </label>
              <label class="check-row standalone" style="margin-top:12px">
                <input type="checkbox" name="tetrisDigitBounce" id="tetrisDigitBounce" %CHK_TETRISDIGITBOUNCE%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Digit bounce</strong><span class="ct-hint">New digit bounces after it rebuilds. Default on.</span></span>
              </label>
              <label class="check-row standalone" style="margin-top:12px">
                <input type="checkbox" name="tetrisShowDate" id="tetrisShowDate" %CHK_TETRISSHOWDATE%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Show date</strong><span class="ct-hint">Uncheck for a cleaner screen. Default on.</span></span>
              </label>
              %READINGS_8%
            </div>

            <!-- Asteroids (style 10) -->
            <div class="subcard" id="asteroidsSettings" style="display:%DSP_CLOCKSTYLE_10%">
              <div class="grid-2">
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="asteroidsShipSpeed">Ship speed</label>
                  <div class="range-row">
                    <input type="range" name="asteroidsShipSpeed" id="asteroidsShipSpeed" min="5" max="25" step="1" value="%V_ASTEROIDSSHIPSPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="asteroidsShipSpeed">%F_ASTEROIDSSHIPSPEED%</span>
                  </div>
                  <p class="field-hint">Thrust and drift speed of the ship. Default 1.2.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="asteroidsRockSpeed">Asteroid speed</label>
                  <div class="range-row">
                    <input type="range" name="asteroidsRockSpeed" id="asteroidsRockSpeed" min="3" max="20" step="1" value="%V_ASTEROIDSROCKSPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="asteroidsRockSpeed">%F_ASTEROIDSROCKSPEED%</span>
                  </div>
                  <p class="field-hint">How fast the rocks drift. Default 0.8.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="asteroidsRockCount">Asteroid count</label>
                  <div class="range-row">
                    <input type="range" name="asteroidsRockCount" id="asteroidsRockCount" min="1" max="4" step="1" value="%V_ASTEROIDSROCKCOUNT%">
                    <span class="range-val" data-for="asteroidsRockCount">%V_ASTEROIDSROCKCOUNT%</span>
                  </div>
                  <p class="field-hint">Wireframe rocks on screen. Default 2.</p>
                </div>
              </div>
              <label class="check-row standalone" style="margin-top:16px">
                <input type="checkbox" name="asteroidsShowDate" id="asteroidsShowDate" %CHK_ASTEROIDSSHOWDATE%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Show date</strong><span class="ct-hint">Off gives the ship the whole screen and centres the clock. Default off.</span></span>
              </label>
              <label class="check-row standalone" style="margin-top:12px">
                <input type="checkbox" name="asteroidsTransparent" id="asteroidsTransparent" %CHK_ASTEROIDSTRANSPARENT%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Transparent digits</strong><span class="ct-hint">Rocks and ship fly through the digits instead of dodging solid time plates. Default on.</span></span>
              </label>
              %READINGS_10%
            </div>

            <!-- TRON (style 16) -->
            <div class="subcard" id="tronSettings" style="display:%DSP_CLOCKSTYLE_16%">
              <div class="field" style="margin-bottom:0">
                <label class="field-label" for="tronBikeStyle">Light cycle sprite</label>
                <div class="select-wrap">
                  <select name="tronBikeStyle" id="tronBikeStyle">
                    <option value="0" %SEL_TRONBIKESTYLE_0%>Side profile</option>
                    <option value="1" %SEL_TRONBIKESTYLE_1%>Overhead</option>
                  </select>
                </div>
                <p class="field-hint">Side profile shows a rider; overhead is a narrower top-down cycle. Default Side profile.</p>
              </div>
              <label class="check-row standalone" style="margin-top:16px">
                <input type="checkbox" name="tronShowGrid" id="tronShowGrid" %CHK_TRONSHOWGRID%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Arena grid</strong><span class="ct-hint">Dots on the arena floor. On a 1-bit panel they are as bright as the trails, so turn this off if it looks busy. Default on.</span></span>
              </label>
              <label class="check-row standalone" style="margin-top:12px">
                <input type="checkbox" name="tronShowBorder" id="tronShowBorder" %CHK_TRONSHOWBORDER%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Arena border</strong><span class="ct-hint">Rectangle around the edge of the screen. Off frees the outermost pixel row, which suits panels with a bezel already framing them. Default on.</span></span>
              </label>
              %READINGS_16%
            </div>

            <!-- Dino Runner (style 11) -->
            <div class="subcard" id="dinoSettings" style="display:%DSP_CLOCKSTYLE_11%">
              <div class="grid-2">
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="dinoSpeed">Run speed</label>
                  <div class="range-row">
                    <input type="range" name="dinoSpeed" id="dinoSpeed" min="5" max="30" step="1" value="%V_DINOSPEED%" data-div="10" data-fixed="1">
                    <span class="range-val" data-for="dinoSpeed">%F_DINOSPEED%</span>
                  </div>
                  <p class="field-hint">How fast the world scrolls past. Default 1.2.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="dinoCactusFreq">Cactus frequency</label>
                  <div class="select-wrap">
                    <select name="dinoCactusFreq" id="dinoCactusFreq">
                      <option value="0" %SEL_DINOCACTUSFREQ_0%>Rare</option>
                      <option value="1" %SEL_DINOCACTUSFREQ_1%>Normal</option>
                      <option value="2" %SEL_DINOCACTUSFREQ_2%>Frequent</option>
                    </select>
                  </div>
                  <p class="field-hint">How often a cactus rolls in to jump. Default Normal.</p>
                </div>
              </div>
              <label class="check-row standalone" style="margin-top:16px">
                <input type="checkbox" name="dinoShowClouds" id="dinoShowClouds" %CHK_DINOSHOWCLOUDS%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Clouds</strong><span class="ct-hint">Parallax clouds drifting in the background. Default on.</span></span>
              </label>
              <label class="check-row standalone" style="margin-top:12px">
                <input type="checkbox" name="dinoShowDate" id="dinoShowDate" %CHK_DINOSHOWDATE%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Show date</strong><span class="ct-hint">Off centres the clock above the runner. Default off.</span></span>
              </label>
              %READINGS_11%
            </div>

            <!-- Weather (style 14) -->
            <div class="subcard" id="weatherSettings" style="display:%DSP_CLOCKSTYLE_14%">
              <div class="field">
                <label class="field-label" for="weatherCity">Find your location</label>
                <div style="display:flex;gap:8px;max-width:520px">
                  <input type="text" id="weatherCity" placeholder="City name..." style="flex:1">
                  <button type="button" class="btn" id="weatherGeoBtn">Search</button>
                </div>
                <p class="field-hint" id="weatherGeoStatus">Search fills in the coordinates below. The lookup runs in your browser.</p>
              </div>
              <div class="grid-2">
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="weatherLat">Latitude</label>
                  <input type="number" name="weatherLat" id="weatherLat" step="any" min="-90" max="90" value="%V_WEATHERLAT%">
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="weatherLon">Longitude</label>
                  <input type="number" name="weatherLon" id="weatherLon" step="any" min="-180" max="180" value="%V_WEATHERLON%">
                </div>
              </div>
              <div class="field" style="margin-top:16px">
                <label class="field-label" for="weatherLayout">Layout</label>
                <div class="select-wrap">
                  <select name="weatherLayout" id="weatherLayout">
                    <option value="0" %SEL_WEATHERLAY_0%>Classic &middot; current weather</option>
                    <option value="1" %SEL_WEATHERLAY_1%>Forecast &middot; three days as rows</option>
                    <option value="2" %SEL_WEATHERLAY_2%>Forecast &middot; three days as columns</option>
                    <option value="3" %SEL_WEATHERLAY_3%>Forecast &middot; next 12 hours</option>
                    <option value="4" %SEL_WEATHERLAY_4%>Forecast &middot; tomorrow in focus</option>
                  </select>
                </div>
              </div>
              <label class="check-row standalone">
                <input type="checkbox" name="weatherFahrenheit" id="weatherFahrenheit" %CHK_WEATHERF%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Fahrenheit</strong><span class="ct-hint">Also shows wind in mph. Default off (Celsius, km/h).</span></span>
              </label>
              <p class="field-hint">Weather data by <a href="https://open-meteo.com/" target="_blank" rel="noopener">Open-Meteo</a>, refreshed every 10 minutes while this clock is on screen or in the rotation. Needs internet access.</p>
              %READINGS_14%
            </div>

            <!-- Dragon Ball (style 19) -->
            <div class="subcard" id="dragonSettings" style="display:%DSP_CLOCKSTYLE_19%">
              <label class="check-row standalone">
                <input type="checkbox" name="dragonIdleTricks" id="dragonIdleTricks" %CHK_DRAGONIDLETRICKS%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Idle tricks</strong><span class="ct-hint">Kata, sparring with his afterimage, ki blasts, the Flying Nimbus, afterimage blinks and power-ups between minutes. Off: he only walks, and runs to the digit instead of blinking. Default on.</span></span>
              </label>
              %READINGS_19%
            </div>

            <!-- Game of Life (style 18) -->
            <div class="subcard" id="lifeSettings" style="display:%DSP_CLOCKSTYLE_18%">
              <div class="grid-2">
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="lifeSpeed">Generations per second</label>
                  <div class="range-row">
                    <input type="range" name="lifeSpeed" id="lifeSpeed" min="2" max="20" step="1" value="%V_LIFESPEED%">
                    <span class="range-val" data-for="lifeSpeed">%V_LIFESPEED%</span>
                  </div>
                  <p class="field-hint">How fast the colony evolves. Default 8.</p>
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="lifeDensity">Colony density</label>
                  <div class="select-wrap">
                    <select name="lifeDensity" id="lifeDensity">
                      <option value="0" %SEL_LIFEDENSITY_0%>Sparse</option>
                      <option value="1" %SEL_LIFEDENSITY_1%>Normal</option>
                      <option value="2" %SEL_LIFEDENSITY_2%>Dense</option>
                    </select>
                  </div>
                  <p class="field-hint">How busy the background gets and how often new gliders arrive. Default Normal.</p>
                </div>
              </div>
              <label class="check-row standalone" style="margin-top:16px">
                <input type="checkbox" name="lifeShowDate" id="lifeShowDate" %CHK_LIFESHOWDATE%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Show date</strong><span class="ct-hint">Off centres the clock in the colony. Default off.</span></span>
              </label>
              <label class="check-row standalone" style="margin-top:12px">
                <input type="checkbox" name="lifeSmallCells" id="lifeSmallCells" %CHK_LIFESMALLCELLS%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Small cells</strong><span class="ct-hint">Finer colony grid behind the standard clock. Always on with Small clock. Default off.</span></span>
              </label>
              <label class="check-row standalone" style="margin-top:12px">
                <input type="checkbox" name="lifeSmallClock" id="lifeSmallClock" %CHK_LIFESMALLCLOCK%>
                <span class="check-box" aria-hidden="true"></span>
                <span class="check-text"><strong>Small clock</strong><span class="ct-hint">Smaller digits on a finer grid, leaving most of the screen to the colony. Default off.</span></span>
              </label>
              <div class="field" id="lifePosFields" style="margin:16px 0 0;display:%DSP_LIFESMALLCLOCK%">
                <label class="field-label" for="lifeClockPos">Clock position</label>
                <div class="select-wrap">
                  <select name="lifeClockPos" id="lifeClockPos">
                    <option value="0" %SEL_LIFECLOCKPOS_0%>Centre</option>
                    <option value="1" %SEL_LIFECLOCKPOS_1%>Top</option>
                    <option value="2" %SEL_LIFECLOCKPOS_2%>Bottom</option>
                  </select>
                </div>
                <p class="field-hint">Top or bottom leaves one large open area for the colony. Default Centre.</p>
              </div>
              %READINGS_18%
            </div>
          </div>

          <div class="card">
            <h2 class="card-title">Time &amp; date</h2>
            <div class="grid-2">
              <div class="field" style="margin-bottom:0">
                <label class="field-label" for="use24Hour">Time format</label>
                <div class="select-wrap">
                  <select name="use24Hour" id="use24Hour">
                    <option value="1" %SEL_USE24HOUR%>24-hour &middot; 14:30</option>
                    <option value="0" %SEL_USE24HOUR_NOT%>12-hour &middot; 2:30 PM</option>
                  </select>
                </div>
              </div>
              <div class="field" style="margin-bottom:0">
                <label class="field-label" for="dateFormat">Date format</label>
                <div class="select-wrap">
                  <select name="dateFormat" id="dateFormat">
                    <option value="0" %SEL_DATEFORMAT_0%>DD/MM/YYYY</option>
                    <option value="1" %SEL_DATEFORMAT_1%>MM/DD/YYYY</option>
                    <option value="2" %SEL_DATEFORMAT_2%>YYYY-MM-DD</option>
                    <option value="3" %SEL_DATEFORMAT_3%>DD.MM.YYYY</option>
                  </select>
                </div>
              </div>
            </div>
          </div>
        </section>

        <!-- AUDIO VISUALIZER -->
        <section class="page" data-page="display">
          <div class="page-header">
            <h1 class="page-h1">Display</h1>
            <p class="page-lede">Tune brightness, the clock colon, refresh behaviour and scheduled night dimming.</p>
          </div>

          <div class="card">
            <h2 class="card-title">Colon &amp; refresh</h2>
            <div class="grid-2">
              <div class="field" style="margin-bottom:0">
                <label class="field-label" for="colonBlinkMode">Clock colon</label>
                <div class="select-wrap">
                  <select name="colonBlinkMode" id="colonBlinkMode">
                    <option value="0" %SEL_COLONBLINKMODE_0%>Solid</option>
                    <option value="1" %SEL_COLONBLINKMODE_1%>Blinking</option>
                    <option value="2" %SEL_COLONBLINKMODE_2%>Off</option>
                  </select>
                </div>
              </div>
              <div class="field" style="margin-bottom:0">
                <label class="field-label" for="colonBlinkRate">Blink rate</label>
                <div class="range-row">
                  <input type="range" name="colonBlinkRate" id="colonBlinkRate" min="5" max="50" step="5" value="%V_COLONBLINKRATE%" data-div="10" data-fixed="1" data-suffix="Hz">
                  <span class="range-val" data-for="colonBlinkRate">%F_COLONBLINKRATE%Hz</span>
                </div>
                  <p class="field-hint">Blink speed. 1.0 Hz is once per second.</p>
              </div>
            </div>
            <div class="field" style="margin:18px 0 0">
              <label class="field-label" for="refreshRateMode">Refresh rate</label>
              <div class="select-wrap">
                <select name="refreshRateMode" id="refreshRateMode">
                  <option value="0" %SEL_REFRESHRATEMODE_0%>Auto (adaptive)</option>
                  <option value="1" %SEL_REFRESHRATEMODE_1%>Manual</option>
                </select>
              </div>
            </div>
            <div class="field" id="refreshRateFields" style="display:%DSP_REFRESHRATEMODE_1%;margin:16px 0 0">
              <label class="field-label" for="refreshRateHz">Manual refresh rate</label>
              <div class="range-row">
                <input type="range" name="refreshRateHz" id="refreshRateHz" min="1" max="60" step="1" value="%V_REFRESHRATEHZ%" data-suffix="Hz">
                <span class="range-val" data-for="refreshRateHz">%V_REFRESHRATEHZ%Hz</span>
              </div>
              <p class="field-hint">Updates per second. Higher is smoother but uses more power.</p>
            </div>
            <div class="note">
              <span class="note-k">auto</span>
              <div>Adaptive mode runs static clocks at <strong>2&nbsp;Hz</strong>, idle animations at <strong>20&nbsp;Hz</strong>, and active scenes up to <strong>40&nbsp;Hz</strong> - a blinking colon roughly doubles OLED lifespan.</div>
            </div>
          </div>

          <div class="card">
            <h2 class="card-title">Brightness</h2>
            <p class="field-hint" id="brightMqttNote" style="margin:0 0 16px;display:none">Set with the light in Home Assistant.</p>
            <div class="field">
              <label class="field-label" for="displayBrightness">Daytime brightness</label>
              <div class="range-row">
                <input type="range" name="displayBrightness" id="displayBrightness" min="%MINBRIGHT%" max="255" step="5" value="%V_DISPLAYBRIGHTNESS%" data-pct="1">
                <span class="range-val" data-for="displayBrightness">%PCT_DISPLAYBRIGHTNESS%%</span>
              </div>
              <p class="field-hint">%HELP_DISPBRIGHT%</p>
            </div>
            <label class="check-row standalone" style="margin-top:6px">
              <input type="checkbox" name="boostAnim" id="boostAnim" %CHK_BOOSTANIMATIONREFRESH%>
              <span class="check-box" aria-hidden="true"></span>
              <span class="check-text"><strong>Smooth animations</strong><span class="ct-hint">Boost the refresh rate during bounces and explosions, then settle back to save power.</span></span>
            </label>
            %LED_SLIDER%
          </div>

          <div class="card">
            <h2 class="card-title">Night mode <span class="tag" id="haLightsTag"></span></h2>
            <p class="field-hint" id="nightMqttNote" style="margin:0;display:none">Not in use while MQTT is set up: the display is a light in Home Assistant then, and your automations decide when it is on and how bright. These settings come back when the MQTT address is cleared on the Home Assistant page.</p>
            <div id="nightCard">
            <label class="check-row standalone">
              <input type="checkbox" name="nightEnabled" id="nightEnabled" %CHK_NIGHTENABLED%>
              <span class="check-box" aria-hidden="true"></span>
              <span class="check-text"><strong>Dim at night, off when the lights are off</strong><span class="ct-hint">Dimmed during these hours while a light is on. Once all of them are off the display goes off too, and returns within seconds of one being switched on.</span></span>
            </label>
            <div class="subcard" id="nightFields">
              <div class="grid-2">
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="nightStart">From</label>
                  <input type="time" name="nightStart" id="nightStart" value="%V_NIGHTSTART%">
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="nightEnd">Until</label>
                  <input type="time" name="nightEnd" id="nightEnd" value="%V_NIGHTEND%">
                </div>
              </div>
              <div class="field" style="margin:18px 0 0">
                <label class="field-label" for="dimBrightness">Night brightness</label>
                <div class="range-row">
                  <input type="range" name="dimBrightness" id="dimBrightness" min="%MINBRIGHT%" max="255" step="5" value="%V_DIMBRIGHTNESS%" data-pct="1">
                  <span class="range-val" data-for="dimBrightness">%PCT_DIMBRIGHTNESS%%</span>
                </div>
                <p class="field-hint">%HELP_DIMBRIGHT%</p>
              </div>
              <div class="field" style="margin:18px 0 0">
                <label class="field-label" for="haLightEntities">Home Assistant lights</label>
                <input type="text" name="haLightEntities" id="haLightEntities" maxlength="199" placeholder="light.bedroom, light.desk" autocapitalize="off" spellcheck="false" value="%V_HALIGHTS%">
                <p class="field-hint">Separate several with commas, or use a light group. Leave empty to only dim. Needs the connection on the Home Assistant page.</p>
              </div>
            </div>
            </div>
          </div>

          %TOUCH_PIN_CARD%
        </section>

        <!-- HOME ASSISTANT -->
        <section class="page" data-page="ha">
          <div class="page-header">
            <h1 class="page-h1">Home Assistant</h1>
            <p class="page-lede">Room sensors, a 3D printer and a media player, read from your own Home Assistant. Leave out what you do not use. MQTT does the reverse and puts the display in Home Assistant.</p>
          </div>

          <div class="card">
            <h2 class="card-title">Connection</h2>
            <div class="field">
              <label class="field-label" for="haUrl">Address</label>
              <input type="text" name="haUrl" id="haUrl" maxlength="100" placeholder="http://192.168.1.10:8123" autocapitalize="off" spellcheck="false" value="%V_HAURL%">
              <p class="field-hint">Local http address, port 8123 if you leave it out. https is not supported. An IP address is the most reliable choice.</p>
            </div>
            <div class="field">
              <label class="field-label" for="haToken">Long-lived access token</label>
              <input type="password" name="haToken" id="haToken" maxlength="255" placeholder="%P_HATOKEN%" autocomplete="new-password">
              <p class="field-hint">In Home Assistant: your profile, Security, Long-lived access tokens. A separate user without admin rights limits what the token can do. It is not shown again or included in exports, and has to be entered again if the address changes. Clearing the address deletes it.</p>
            </div>
            <p class="field-hint">Entity ids for the cards below are listed in Home Assistant under Developer tools, States.</p>
          </div>

          <div class="card">
            <h2 class="card-title">MQTT <span class="tag" id="mqttTag"></span></h2>
            <p class="field-hint" style="margin:0 0 16px">Adds the display to Home Assistant as a device: a light that switches and dims the panel, the clock face, the screen, a next screen button and firmware updates. It takes the place of night mode. Needs the MQTT integration and a broker, such as the Mosquitto add-on.</p>
            <div class="field">
              <label class="field-label" for="mqttAddress">Broker address</label>
              <input type="text" name="mqttAddress" id="mqttAddress" maxlength="80" placeholder="192.168.1.10" autocapitalize="off" spellcheck="false" value="%V_MQTTADDRESS%">
              <p class="field-hint">With the add-on, the address of Home Assistant itself. Port 1883 if you leave it out; encrypted connections are not supported. Clear it to stop using MQTT.</p>
            </div>
            <div class="grid-2">
              <div class="field" style="margin-bottom:0">
                <label class="field-label" for="mqttUser">User</label>
                <input type="text" name="mqttUser" id="mqttUser" maxlength="64" autocapitalize="off" spellcheck="false" autocomplete="off" value="%V_MQTTUSER%">
              </div>
              <div class="field" style="margin-bottom:0">
                <label class="field-label" for="mqttPassword">Password</label>
                <input type="password" name="mqttPassword" id="mqttPassword" maxlength="64" placeholder="%P_MQTTPASS%" autocomplete="new-password">
              </div>
            </div>
            <p class="field-hint">The add-on accepts any Home Assistant user; a separate one is best. The password is not shown again or included in exports, and has to be entered again if the address changes.</p>
          </div>

          <div class="card">
            <h2 class="card-title">Room <span class="tag" id="haRoomTag"></span></h2>
            <div class="grid-2">
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="haTempEntity">Temperature</label>
                  <input type="text" name="haTempEntity" id="haTempEntity" maxlength="79" placeholder="sensor.living_room_temperature" autocapitalize="off" spellcheck="false" value="%V_HATEMP%">
                </div>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="haHumEntity">Humidity</label>
                  <input type="text" name="haHumEntity" id="haHumEntity" maxlength="79" placeholder="sensor.living_room_humidity" autocapitalize="off" spellcheck="false" value="%V_HAHUM%">
                </div>
            </div>
            <p class="field-hint">Leave one empty to show only the other. Celsius or Fahrenheit follows Home Assistant. They are on the <strong>Room</strong> clock, and on every other clock with <strong>Room temperature and humidity</strong> switched on (Clock page).</p>
          </div>

          <div class="card">
            <h2 class="card-title">3D printer <span class="tag" id="haPrinterTag"></span></h2>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="haPrinterEntity">Print status sensor</label>
                  <input type="text" name="haPrinterEntity" id="haPrinterEntity" maxlength="79" placeholder="sensor.a1_print_status" autocapitalize="off" spellcheck="false" value="%V_HAPRINTER%">
                </div>
            <p class="field-hint">For the Bambu Lab integration. Enter only the <strong>Print status</strong> sensor; progress, time left, stage, job name and temperatures are found from its name.</p>
            <label class="check-row standalone" style="margin-top:16px">
              <input type="checkbox" name="printerAuto" id="printerAuto" %CHK_PRINTERAUTO%>
              <span class="check-box" aria-hidden="true"></span>
              <span class="check-text"><strong>Show while printing</strong><span class="ct-hint">Appears when a print starts and stays five minutes after it ends.</span></span>
            </label>
          </div>

          <div class="card">
            <h2 class="card-title">Now playing <span class="tag" id="haMediaTag"></span></h2>
                <div class="field" style="margin-bottom:0">
                  <label class="field-label" for="haMediaEntity">Media player</label>
                  <input type="text" name="haMediaEntity" id="haMediaEntity" maxlength="79" placeholder="media_player.fw13" autocapitalize="off" spellcheck="false" value="%V_HAMEDIA%">
                </div>
            <label class="check-row standalone" style="margin-top:16px">
              <input type="checkbox" name="mediaAuto" id="mediaAuto" %CHK_MEDIAAUTO%>
              <span class="check-box" aria-hidden="true"></span>
              <span class="check-text"><strong>Show while playing</strong><span class="ct-hint">Appears within a few seconds and leaves when playback stops. With a print running too, the two take turns every 15 seconds.</span></span>
            </label>
          </div>

          <div class="card">
            <h2 class="card-title">Screens and button</h2>
            <div class="grid-2">
              <div class="field" style="margin-bottom:0">
                <label class="field-label" for="buttonStyles">A press moves through</label>
                <div class="select-wrap">
                  <select name="buttonStyles" id="buttonStyles">
                    <option value="0" %SEL_BUTTONSTYLES_0%>Screens: clock, printer, player</option>
                    <option value="1" %SEL_BUTTONSTYLES_1%>Clock styles</option>
                  </select>
                </div>
              </div>
              <div class="field" style="margin-bottom:0">
                <label class="field-label" for="screenHold">Keep my choice for (seconds)</label>
                <input type="number" name="screenHold" id="screenHold" min="5" max="3600" step="1" value="%V_SCREENHOLD%">
              </div>
            </div>
            <p class="field-hint">Applies to the touch sensor and to any button in Home Assistant whose automation opens <code>http://<span id="haBtnHost">%V_DEVICENAME%.local</span>/api/screen/next</code>. <button type="button" class="btn" id="haNextBtn" style="margin-left:6px">Try a press</button></p>
          </div>
        </section>

        <section class="page" data-page="network">
          <div class="page-header">
            <h1 class="page-h1">Network</h1>
            <p class="page-lede">Device name, mDNS hostname and how the device gets its IP address.</p>
          </div>

          <div class="card">
            <h2 class="card-title">Identity</h2>
            <div class="field" style="margin-bottom:0">
              <label class="field-label" for="deviceName">Device name</label>
              <input type="text" name="deviceName" id="deviceName" value="%V_DEVICENAME%" maxlength="31" pattern="^[a-zA-Z][a-zA-Z0-9-]*$">
              <p class="field-hint">Reachable at <code><span id="hostPreview">%V_DEVICENAME%</span>.local</code>. Letters, numbers and hyphens only.</p>
            </div>
          </div>

          <div class="card">
            <h2 class="card-title">IP address</h2>
            <div class="field">
              <label class="field-label" for="useStaticIP">Address mode</label>
              <div class="select-wrap">
                <select name="useStaticIP" id="useStaticIP">
                  <option value="0" %SEL_USESTATICIP_NOT%>DHCP &middot; automatic</option>
                  <option value="1" %SEL_USESTATICIP%>Static IP</option>
                </select>
              </div>
            </div>
            <div class="subcard" id="staticFields" style="display:%DSP_USESTATICIP%">
              <div class="grid-2">
                <div class="field" style="margin-bottom:0"><label class="field-label" for="staticIP">Static IP</label><input type="text" name="staticIP" id="staticIP" value="%V_STATICIP%" placeholder="192.168.1.100" pattern="^(?:[0-9]{1,3}\.){3}[0-9]{1,3}$"></div>
                <div class="field" style="margin-bottom:0"><label class="field-label" for="gateway">Gateway</label><input type="text" name="gateway" id="gateway" value="%V_GATEWAY%" placeholder="192.168.1.1" pattern="^(?:[0-9]{1,3}\.){3}[0-9]{1,3}$"></div>
                <div class="field" style="margin-bottom:0"><label class="field-label" for="subnet">Subnet mask</label><input type="text" name="subnet" id="subnet" value="%V_SUBNET%" placeholder="255.255.255.0" pattern="^(?:[0-9]{1,3}\.){3}[0-9]{1,3}$"></div>
                <div class="field" style="margin-bottom:0"><label class="field-label" for="dns1">Primary DNS</label><input type="text" name="dns1" id="dns1" value="%V_DNS1%" placeholder="8.8.8.8" pattern="^(?:[0-9]{1,3}\.){3}[0-9]{1,3}$"></div>
                <div class="field" style="margin-bottom:0"><label class="field-label" for="dns2">Secondary DNS</label><input type="text" name="dns2" id="dns2" value="%V_DNS2%" placeholder="8.8.4.4" pattern="^(?:[0-9]{1,3}\.){3}[0-9]{1,3}$"></div>
              </div>
            </div>
            <div class="note warn">
              <span class="note-k">restart</span>
              <div>Switching to a static IP reboots the device. Make sure the address doesn't clash with anything else on your network.</div>
            </div>
            <label class="check-row standalone" style="margin-top:16px">
              <input type="checkbox" name="showIPAtBoot" id="showIPAtBoot" value="1" %CHK_SHOWIPATBOOT%>
              <span class="check-box" aria-hidden="true"></span>
              <span class="check-text"><strong>Show IP at startup</strong><span class="ct-hint">Display the IP address on the OLED for 5 seconds after boot.</span></span>
            </label>
          </div>

          <div class="card">
            <h2 class="card-title">Time servers (NTP)</h2>
            <div class="grid-2">
              <div class="field" style="margin-bottom:0"><label class="field-label" for="ntpServer1">Primary NTP</label><input type="text" name="ntpServer1" id="ntpServer1" value="%V_NTPSERVER1%" maxlength="63" placeholder="pool.ntp.org"></div>
              <div class="field" style="margin-bottom:0"><label class="field-label" for="ntpServer2">Secondary NTP</label><input type="text" name="ntpServer2" id="ntpServer2" value="%V_NTPSERVER2%" maxlength="63" placeholder="time.nist.gov"></div>
            </div>
            <div style="margin-top:12px;display:flex;gap:10px;align-items:center;flex-wrap:wrap">
              <button type="button" class="btn" id="ntpTestBtn">Test</button>
              <span id="ntpTestResult" style="font-size:13px"></span>
            </div>
            <p class="field-hint">Hostname or IP of the time source. Leave a field blank to use the default. Secondary is optional. Test checks whether each configured server answers.</p>
          </div>
        </section>

        <!-- TIMEZONE -->
        <section class="page" data-page="timezone">
          <div class="page-header">
            <h1 class="page-h1">Timezone</h1>
            <p class="page-lede">Sets the clock's region. Daylight-saving transitions are handled automatically.</p>
          </div>
          <div class="card">
            <h2 class="card-title">Region</h2>
            <div class="field" style="margin-bottom:0">
              <label class="field-label" for="timezoneRegion">Timezone region</label>
              <div class="select-wrap">
                <select name="timezoneRegion" id="timezoneRegion">%OPT_TZ%</select>
              </div>
              <p class="field-hint">The system automatically switches between standard and daylight saving time for the selected region.</p>
            </div>
          </div>
        </section>

        <!-- FIRMWARE -->
        <section class="page" data-page="firmware">
          <div class="page-header">
            <h1 class="page-h1">Maintenance</h1>
            <p class="page-lede">Update firmware over the air, back up or restore your configuration, and reset the device.</p>
          </div>

          <div class="card">
            <h2 class="card-title">Update over the air</h2>
            <div class="crt oled-preview" style="max-width:360px">
              <div class="oled-pv-head"><span class="ttl">installed</span><span class="meta">%CHIPMODEL% &middot; %DISPLAYMODEL%</span></div>
              <dl class="sr-rows" style="position:relative;z-index:1">
                <div class="sr-row"><dt>version</dt><dd>v%VER%</dd></div>
                <div class="sr-row"><dt>built</dt><dd>%BUILT%</dd></div>
                <div class="sr-row"><dt>memory</dt><dd id="fwHeap">%HEAP% KB</dd></div>
              </dl>
            </div>
            <div class="ota-drop" id="otaDrop">
              <span class="px" style="clip-path:polygon(40% 0,60% 0,60% 45%,85% 45%,50% 85%,15% 45%,40% 45%)"></span>
              <div class="big">Drop a <code>.bin</code> firmware here</div>
              <div class="small">or <button type="button" class="browse" id="otaBrowse">browse for a file</button> - the device reboots automatically when done</div>
              <input type="file" id="otaFile" accept=".bin" hidden>
            </div>
            <div class="ota-progress" id="otaProgress">
              <div class="ota-bar"><i id="otaFill"></i></div>
              <div class="ota-pct" id="otaPct">Uploading... 0%</div>
            </div>
            <div class="note plain">
              <span class="note-k">github</span>
              <div><span id="updText">Looking for updates...</span>
                <div class="page-actions" style="margin-top:10px">
                  <button type="button" class="btn btn-accent" id="updInstall" hidden>Install</button>
                  <button type="button" class="btn" id="updCheck">Check now</button>
                </div>
              </div>
            </div>
            <label class="check-row standalone" style="margin-top:16px">
              <input type="checkbox" name="updateAuto" id="updateAuto" %CHK_UPDATEAUTO%>
              <span class="check-box" aria-hidden="true"></span>
              <span class="check-text"><strong>Install updates automatically</strong><span class="ct-hint">The device looks for new versions on GitHub every six hours and installs them between 4 and 5 in the morning. A version that fails to run is undone and not tried again.</span></span>
            </label>
            <div class="note warn">
              <span class="note-k">care</span>
              <div>Don't unplug or close this tab during an update. Flashing the wrong board image can require a USB re-flash to recover.</div>
            </div>
            <div class="note warn" style="%OTAWARNSTYLE%">
              <span class="note-k">partition</span>
              <div>New features (extra clock animations and this redesigned web page) have made the firmware bigger, and it is now close to the size limit for over-the-air updates on older devices. A future update may be <strong>too large to install from this page</strong> until your device is updated to the newer storage layout - a one-time step. <strong>If an update ever fails with a "size" or "no space" error</strong>, don't worry: just <strong>Export your config below first</strong>, then plug the device into a computer and re-flash it once with the <a href="https://keralots.github.io/SmallOLED-PCMonitor/" target="_blank" rel="noopener">browser flasher of the original project</a>. That updates the storage layout and installs the original firmware; then install this firmware from its web page and Import your backup.</div>
            </div>
          </div>

          <div class="card">
            <h2 class="card-title">Configuration backup</h2>
            <p class="field-hint" style="margin:0 0 14px">Save all settings to a JSON file, or restore them on this or another device.</p>
            <div class="page-actions" style="margin-top:0">
              <button type="button" class="btn" id="exportBtn"><span class="gl"></span> Export config</button>
              <button type="button" class="btn" id="importBtn"><span class="gl"></span> Import config</button>
              <input type="file" id="importFile" accept=".json" hidden>
            </div>
          </div>

          <div class="card">
            <h2 class="card-title">Factory reset</h2>
            <div class="note warn">
              <span class="note-k">danger</span>
              <div>Erases <strong>all settings and WiFi credentials</strong> and restarts into AP setup mode. This cannot be undone - export a backup first.</div>
            </div>
            <div class="page-actions">
              <button type="button" class="btn btn-danger" id="resetBtn">Factory reset</button>
            </div>
          </div>
        </section>

      </form>
    </div>
  </main>
</div>
</div>

<div class="save-bar">
  <div class="save-bar-inner">
    <div class="save-meta clean" id="saveMeta"><span class="dot"></span><span class="txt">All saved</span></div>
    <button type="submit" form="cfgForm" class="btn btn-accent btn-lg" id="saveBtn">Save &amp; apply</button>
  </div>
</div>

<script>window.SOLED={minBright:%MINBRIGHT%,ver:"%VER%",chip:"%CHIPMODEL%",disp:"%DISPLAYMODEL%",upd:"%UPDATE_BASE%",updFile:"%UPDATE_FILE%"};</script>
<script src="/portal.js?v=%ASSETVER%"></script>
</body>
</html>
)PAGE";

// ============================================================================
//  PORTAL_CSS - served verbatim from /portal.css (no %TOKEN% substitution).
// ============================================================================
static const char PORTAL_CSS[] PROGMEM = R"CSS(:root{--paper:#f4f0e7;--paper-2:#efe9db;--sidebar:#f1ece0;--card:#fcfaf4;--card-2:#f6f1e6;--inset:#eee7d6;--ink:#24221c;--ink-soft:#3a382f;--mute:#6c675b;--dim:#8a8472;--faint:#a39c89;--line:#e4ddcc;--line-soft:#ece6d7;--line-2:#d4cbb5;--accent:#1f8a5b;--accent-d:#176c47;--accent-l:#2ba169;--accent-soft:rgba(31,138,91,0.12);--accent-line:rgba(31,138,91,0.32);--on-accent:#ffffff;--ok:#1f8a5b;--warn:#b8740d;--err:#c0392b;--crt-bg:#131e18;--crt-fg:#84f3ad;--crt-dim:#4d8a67;--crt-line:#0c140f;--crt-glow:rgba(132,243,173,0.35);--sans:ui-sans-serif,system-ui,-apple-system,"Segoe UI",Roboto,"Helvetica Neue",Arial,sans-serif;--mono:ui-monospace,"SF Mono","JetBrains Mono",Menlo,Consolas,"Liberation Mono",monospace;--r-sm:6px;--r-md:9px;--r-lg:14px;--sidebar-w:248px;--topbar-h:58px;--shadow-card:0 1px 2px rgba(80,65,35,0.05);--shadow-pop:0 14px 40px rgba(40,33,18,0.16)}[data-accent="amber"]{--accent:#b97512;--accent-d:#97600d;--accent-l:#cf8a1f;--accent-soft:rgba(185,117,18,0.13);--accent-line:rgba(185,117,18,0.34);--ok:#1f8a5b;--crt-bg:#1a1209;--crt-fg:#ffcf7a;--crt-dim:#9c7636;--crt-line:#0d0903;--crt-glow:rgba(255,207,122,0.38)}[data-mode="dark"]{--paper:#161512;--paper-2:#1e1c17;--sidebar:#131210;--card:#201e18;--card-2:#1a1813;--inset:#14130e;--ink:#ece7d8;--ink-soft:#d8d2c0;--mute:#aaa28c;--dim:#847c66;--faint:#5f5847;--line:#2c2920;--line-soft:#24211a;--line-2:#403b2c;--accent:#36b478;--accent-d:#44c98a;--accent-l:#2ba169;--accent-soft:rgba(54,180,120,0.16);--accent-line:rgba(54,180,120,0.40);--ok:#36b478;--shadow-card:0 1px 2px rgba(0,0,0,0.35)}[data-mode="dark"][data-accent="amber"]{--accent:#e0a23f;--accent-d:#f0b556;--accent-l:#c98c2f;--accent-soft:rgba(224,162,63,0.16);--accent-line:rgba(224,162,63,0.40);--crt-bg:#1a1209;--crt-fg:#ffcf7a;--crt-dim:#9c7636;--crt-line:#0d0903;--crt-glow:rgba(255,207,122,0.38)}*{box-sizing:border-box}html,body{margin:0;padding:0;background:var(--paper);color:var(--ink);font-family:var(--sans);font-size:15px;line-height:1.55;-webkit-font-smoothing:antialiased;-moz-osx-font-smoothing:grayscale;min-height:100vh}body{transition:background 200ms ease,color 200ms ease}a{color:var(--accent-d);text-decoration:none;transition:color 120ms ease}a:hover{color:var(--accent)}::selection{background:var(--accent-soft)}.app{background:var(--paper);min-height:100vh}.topbar{position:sticky;top:0;z-index:50;height:var(--topbar-h);display:flex;align-items:center;gap:14px;padding:0 24px;background:color-mix(in oklab,var(--paper) 90%,transparent);backdrop-filter:blur(10px) saturate(1.05);border-bottom:1px solid var(--line)}.tb-brand{display:flex;align-items:center;gap:10px;min-width:0}.brand-mark{width:28px;height:28px;border-radius:7px;background:var(--accent);display:grid;place-items:center;flex:none;box-shadow:0 0 0 3px var(--accent-soft)}.brand-mark::after{content:"";width:13px;height:13px;background:linear-gradient(#fff 0 0) 0 0 / 5.5px 5.5px no-repeat,linear-gradient(#fff 0 0) 7.5px 7.5px / 5.5px 5.5px no-repeat,linear-gradient(rgba(255,255,255,.55) 0 0) 7.5px 0 / 5.5px 5.5px no-repeat,linear-gradient(rgba(255,255,255,.55) 0 0) 0 7.5px / 5.5px 5.5px no-repeat}.tb-name{font-weight:600;color:var(--ink);letter-spacing:-0.01em;font-size:15px}.tb-ver{font-family:var(--mono);font-size:11px;color:var(--mute);background:var(--paper-2);border:1px solid var(--line);border-radius:999px;padding:2px 8px}.tb-new{font:inherit;font-family:var(--mono);font-size:11px;color:var(--on-accent);background:var(--accent);border:0;border-radius:999px;padding:3px 9px;cursor:pointer;white-space:nowrap}.tb-sep{width:1px;height:22px;background:var(--line-2);margin:0 4px}.tb-crumb{font-size:14px;color:var(--mute);font-weight:500}.tb-right{margin-left:auto;display:flex;align-items:center;gap:12px}.hamburger{display:none;width:34px;height:34px;flex:none;padding:0;cursor:pointer;align-items:center;justify-content:center;background:var(--paper-2);border:1px solid var(--line);border-radius:8px;transition:background 120ms ease,border-color 120ms ease}.hamburger:hover{background:var(--card);border-color:var(--line-2)}.hamburger>span,.hamburger>span::before,.hamburger>span::after{content:"";display:block;width:16px;height:1.6px;border-radius:2px;background:var(--ink);transition:transform 180ms ease,opacity 120ms ease}.hamburger>span{position:relative}.hamburger>span::before{position:absolute;left:0;top:-5px}.hamburger>span::after{position:absolute;left:0;top:5px}html.nav-open .hamburger>span{background:transparent}html.nav-open .hamburger>span::before{transform:translateY(5px) rotate(45deg)}html.nav-open .hamburger>span::after{transform:translateY(-5px) rotate(-45deg)}.nav-scrim{display:none}.acc-pick{display:flex;align-items:center;gap:6px}.acc-pick .lab{font-family:var(--mono);font-size:10px;letter-spacing:0.07em;text-transform:uppercase;color:var(--faint);margin-right:2px}.acc-sw{width:22px;height:22px;border-radius:999px;border:2px solid transparent;cursor:pointer;padding:0;background:var(--paper-2);display:grid;place-items:center;transition:border-color 120ms ease,transform 80ms ease}.acc-sw:hover{transform:scale(1.08)}.acc-sw i{width:13px;height:13px;border-radius:999px;display:block}.acc-sw[data-acc="green"] i{background:#1f8a5b}.acc-sw[data-acc="amber"] i{background:#b97512}.acc-sw.on{border-color:var(--accent)}.mode-toggle{display:inline-flex;background:var(--paper-2);border:1px solid var(--line);border-radius:999px;padding:3px;gap:2px}.mode-toggle button{font:inherit;font-family:var(--mono);font-size:11.5px;cursor:pointer;border:0;background:transparent;color:var(--mute);padding:5px 11px;border-radius:999px;display:inline-flex;align-items:center;gap:6px;transition:background 120ms ease,color 120ms ease}.mode-toggle button:hover{color:var(--ink)}.mode-toggle button.on{background:var(--card);color:var(--ink);box-shadow:var(--shadow-card)}.mode-toggle .ic{width:11px;height:11px;border-radius:999px}.mode-toggle button[data-mode="light"] .ic{background:#e0a23f;box-shadow:0 0 0 2px color-mix(in oklab,#e0a23f 30%,transparent)}.mode-toggle button[data-mode="dark"] .ic{background:transparent;box-shadow:inset -3px -1px 0 0 var(--mute)}.workspace{display:grid;grid-template-columns:var(--sidebar-w) minmax(0,1fr);align-items:start;background:var(--paper);min-height:calc(100vh - var(--topbar-h))}.sidebar{position:sticky;top:var(--topbar-h);align-self:start;height:calc(100vh - var(--topbar-h));overflow-y:auto;border-right:1px solid var(--line);background:var(--sidebar);padding:22px 16px 26px;display:flex;flex-direction:column;gap:22px;scrollbar-width:thin;scrollbar-color:var(--line-2) transparent}.sidebar::-webkit-scrollbar{width:6px}.sidebar::-webkit-scrollbar-thumb{background:var(--line-2);border-radius:999px}.nav-group{display:flex;flex-direction:column;gap:2px}.nav-group + .nav-group{margin-top:14px}.nav-label{font-family:var(--mono);font-size:10px;letter-spacing:0.1em;text-transform:uppercase;color:var(--faint);padding:0 10px;margin-bottom:6px}.nav-item{display:flex;align-items:center;gap:9px;width:100%;text-align:left;padding:9px 11px;border-radius:8px;border:0;background:transparent;cursor:pointer;font:inherit;font-size:14px;color:var(--mute);position:relative;transition:background 120ms ease,color 120ms ease}.nav-item:hover{background:var(--paper-2);color:var(--ink)}.nav-item.active{background:var(--card);color:var(--ink);font-weight:600;box-shadow:var(--shadow-card)}.nav-item.active::before{content:"";position:absolute;left:0;top:8px;bottom:8px;width:3px;border-radius:3px;background:var(--accent)}.sidebar-spacer{flex:1 1 auto;min-height:8px}.rail-label{font-family:var(--mono);font-size:10px;letter-spacing:0.09em;text-transform:uppercase;color:var(--faint);margin:0 0 8px 2px}.status-readout{background:var(--crt-bg);border:1px solid var(--crt-line);border-radius:var(--r-md);padding:12px 13px;position:relative;overflow:hidden;box-shadow:inset 0 0 24px rgba(0,0,0,.55),inset 0 0 3px var(--crt-glow);font-family:var(--mono)}.status-readout::after{content:"";position:absolute;inset:0;pointer-events:none;background:repeating-linear-gradient(0deg,rgba(0,0,0,.14) 0 1px,transparent 1px 3px)}.sr-head{display:flex;align-items:center;gap:8px;margin-bottom:10px;position:relative;z-index:1}.sr-led{width:8px;height:8px;border-radius:999px;flex:none;background:var(--crt-fg);box-shadow:0 0 7px var(--crt-glow)}.sr-led.online{animation:led-pulse 2.4s ease-in-out infinite}.sr-led.offline{background:var(--crt-dim);box-shadow:none;animation:none}@keyframes led-pulse{0%,100%{opacity:1}50%{opacity:.45}}@media (prefers-reduced-motion:reduce){.sr-led.online{animation:none}}.sr-title{font-size:10.5px;letter-spacing:0.05em;text-transform:uppercase;color:var(--crt-dim)}.sr-rows{display:flex;flex-direction:column;gap:5px;position:relative;z-index:1;margin:0}.sr-row{display:grid;grid-template-columns:50px 1fr;gap:9px;align-items:baseline;font-size:11.5px}.sr-row dt{color:var(--crt-dim)}.sr-row dd{margin:0;color:var(--crt-fg);text-shadow:0 0 6px var(--crt-glow);word-break:break-word}.about{font-family:var(--mono);font-size:11px;color:var(--faint);display:flex;flex-direction:column;gap:5px;padding:0 2px}.about .line b{color:var(--ink-soft);font-weight:600}.about a{display:inline-flex;align-items:center;gap:6px;color:var(--accent-d)}.about a:hover{color:var(--accent)}.about a .gh{width:11px;height:11px;border-radius:3px;background:var(--accent);flex:none}.content{padding:34px 40px 130px;min-width:0}.content-inner{max-width:860px}.page{display:none}.page.active{display:block}.page-header{margin-bottom:24px}.page-h1{margin:0;font-size:25px;font-weight:600;letter-spacing:-0.02em;color:var(--ink)}.page-lede{margin:7px 0 0;color:var(--mute);font-size:14.5px;max-width:64ch;text-wrap:pretty}.page-actions{display:flex;gap:10px;margin-top:16px;flex-wrap:wrap}.card{background:var(--card);border:1px solid var(--line);border-radius:var(--r-lg);padding:22px 24px;margin-bottom:18px;box-shadow:var(--shadow-card)}.card-title{display:flex;align-items:center;gap:10px;font-size:15px;font-weight:600;color:var(--ink);margin:0 0 18px;letter-spacing:-0.01em}.card-title .tag{font-family:var(--mono);font-size:9.5px;letter-spacing:0.05em;text-transform:uppercase;color:var(--dim);background:var(--paper-2);border:1px solid var(--line);border-radius:999px;padding:2px 8px;font-weight:500}.field{margin-bottom:18px}.field:last-child{margin-bottom:0}.field-label{display:block;font-family:var(--mono);font-size:11px;letter-spacing:0.05em;text-transform:uppercase;color:var(--dim);margin:0 0 8px}.field-hint{color:var(--dim);font-size:12.5px;margin:7px 0 0;max-width:70ch;text-wrap:pretty}.field-hint code,.note code,.field-label code{font-family:var(--mono);font-size:0.9em;background:var(--inset);border:1px solid var(--line);border-radius:5px;padding:1px 6px;color:var(--ink-soft)}.select-wrap{position:relative;max-width:520px}.select-wrap::after{content:"";position:absolute;right:14px;top:50%;width:8px;height:8px;border-right:1.5px solid var(--mute);border-bottom:1.5px solid var(--mute);transform:translateY(-70%) rotate(45deg);pointer-events:none}select,input[type="text"],input[type="password"],input[type="time"],input[type="number"]{appearance:none;-webkit-appearance:none;width:100%;max-width:520px;background:var(--card);color:var(--ink);border:1px solid var(--line-2);border-radius:var(--r-md);padding:11px 14px;font:inherit;font-size:14px;box-shadow:var(--shadow-card);transition:border-color 120ms ease,box-shadow 120ms ease}select{padding-right:36px;cursor:pointer}select:hover,input[type="text"]:hover,input[type="password"]:hover,input[type="number"]:hover{border-color:var(--line-2)}select:focus,input:focus{outline:none;border-color:var(--accent-line);box-shadow:0 0 0 3px var(--accent-soft)}input::placeholder{color:var(--faint)}.range-row{display:flex;align-items:center;gap:14px;max-width:520px}input[type="range"]{-webkit-appearance:none;appearance:none;flex:1;height:4px;border-radius:999px;background:var(--line-2);cursor:pointer;margin:12px 0}input[type="range"]::-webkit-slider-thumb{-webkit-appearance:none;appearance:none;width:18px;height:18px;border-radius:50%;background:var(--accent);border:3px solid var(--card);box-shadow:0 1px 4px rgba(0,0,0,.25);cursor:pointer;transition:transform 80ms ease}input[type="range"]::-webkit-slider-thumb:hover{transform:scale(1.12)}input[type="range"]::-moz-range-thumb{width:16px;height:16px;border-radius:50%;background:var(--accent);border:3px solid var(--card);cursor:pointer}.range-val{font-family:var(--mono);font-size:13px;color:var(--accent-d);background:var(--accent-soft);border:1px solid var(--accent-line);border-radius:6px;padding:3px 9px;min-width:56px;text-align:center;flex:none}.check-list{display:flex;flex-direction:column}.check-row{display:flex;align-items:flex-start;gap:12px;cursor:pointer;padding:13px 0;border-top:1px solid var(--line-soft)}.check-row:first-child{border-top:0;padding-top:4px}.check-row.standalone{border-top:0;padding:0}.check-row input[type="checkbox"]{position:absolute;opacity:0;width:0;height:0}.check-box{flex:none;width:20px;height:20px;margin-top:0;border-radius:5px;border:1.5px solid var(--line-2);background:var(--card);display:grid;place-items:center;transition:background 120ms ease,border-color 120ms ease}.check-box::after{content:"";width:9px;height:9px;border-radius:2px;background:var(--on-accent);transform:scale(0);transition:transform 130ms cubic-bezier(.3,1.4,.5,1);clip-path:polygon(0 40%,38% 40%,38% 0,62% 0,62% 40%,100% 40%,100% 64%,62% 64%,62% 100%,38% 100%,38% 64%,0 64%)}.check-row input:checked + .check-box{border-color:var(--accent);background:var(--accent)}.check-row input:checked + .check-box::after{transform:scale(1)}.check-row input:focus-visible + .check-box{box-shadow:0 0 0 3px var(--accent-soft)}.check-text{font-size:14px;color:var(--ink-soft)}.check-text strong{color:var(--ink);font-weight:600}.check-text .ct-hint{display:block;color:var(--dim);font-size:12.5px;margin-top:2px}.subcard{margin-top:16px;padding:16px 18px;border-radius:var(--r-md);background:var(--card-2);border:1px solid var(--line)}.grid-2{display:grid;grid-template-columns:1fr 1fr;gap:16px}@media (max-width:560px){.grid-2{grid-template-columns:1fr}}.divider{border:0;border-top:1px solid var(--line);margin:20px 0}.note{display:flex;gap:11px;align-items:flex-start;max-width:72ch;margin:16px 0 0;padding:12px 14px;background:var(--card-2);border:1px solid var(--line);border-left:2px solid var(--accent);border-radius:var(--r-sm);font-size:13.5px;color:var(--mute);text-wrap:pretty}.note.warn{border-left-color:var(--warn)}.note.plain{border-left-color:var(--line-2)}.note .note-k{flex:none;font-family:var(--mono);font-size:10.5px;letter-spacing:0.05em;text-transform:uppercase;color:var(--accent-d);margin-top:3px}.note.warn .note-k{color:var(--warn)}.note.plain .note-k{color:var(--dim)}.note strong{color:var(--ink);font-weight:600}.btn{font:inherit;font-weight:600;font-size:13.5px;display:inline-flex;align-items:center;gap:8px;padding:9px 15px;border-radius:var(--r-md);cursor:pointer;border:1px solid var(--line-2);background:var(--card);color:var(--ink);transition:background 120ms ease,border-color 120ms ease,filter 120ms ease,transform 80ms ease}.btn:hover{background:var(--card-2)}.btn:active{transform:translateY(1px)}.btn:disabled{opacity:.6;cursor:default}.btn .gl{width:12px;height:12px;flex:none;border-radius:2px;background:var(--accent)}.btn-accent{background:var(--accent);border-color:var(--accent-d);color:var(--on-accent)}.btn-accent .gl{background:var(--on-accent)}.btn-accent:hover{filter:brightness(1.05);background:var(--accent)}.btn-danger{color:var(--err);border-color:color-mix(in oklab,var(--err) 36%,var(--line-2))}.btn-danger:hover{background:color-mix(in oklab,var(--err) 8%,var(--card))}.btn-lg{padding:11px 20px;font-size:14px}.crt{background:var(--crt-bg);border:1px solid var(--crt-line);border-radius:var(--r-md);position:relative;overflow:hidden;font-family:var(--mono);box-shadow:inset 0 0 24px rgba(0,0,0,.55),inset 0 0 3px var(--crt-glow)}.crt::after{content:"";position:absolute;inset:0;pointer-events:none;background:repeating-linear-gradient(0deg,rgba(0,0,0,.14) 0 1px,transparent 1px 3px)}.oled-preview{max-width:100%;margin-bottom:18px;padding:14px 15px}.oled-pv-head{display:flex;align-items:center;justify-content:space-between;gap:12px;margin-bottom:12px;position:relative;z-index:1}.oled-pv-head .ttl{color:var(--crt-fg);font-size:12.5px;text-shadow:0 0 6px var(--crt-glow)}.oled-pv-head .meta{color:var(--crt-dim);font-size:11px}.ota-drop{border:1.5px dashed var(--line-2);border-radius:var(--r-md);padding:26px 20px;text-align:center;background:var(--card-2);transition:border-color 120ms ease,background 120ms ease}.ota-drop.drag{border-color:var(--accent);background:var(--accent-soft)}.ota-drop .px{width:22px;height:22px;margin:0 auto 10px;background:var(--accent)}.ota-drop .big{font-weight:600;color:var(--ink);font-size:15px}.ota-drop .small{color:var(--dim);font-size:13px;margin-top:4px}.ota-drop .browse{color:var(--accent-d);text-decoration:underline;text-underline-offset:2px;cursor:pointer;border:0;background:0;font:inherit}.ota-progress{margin-top:16px;display:none}.ota-progress.show{display:block}.ota-bar{height:10px;border-radius:999px;background:var(--inset);border:1px solid var(--line);overflow:hidden}.ota-bar>i{display:block;height:100%;width:0%;background:var(--accent);transition:width 240ms ease}.ota-pct{font-family:var(--mono);font-size:12px;color:var(--mute);margin-top:7px}.save-bar{position:fixed;left:0;right:0;bottom:0;z-index:40;background:color-mix(in oklab,var(--paper) 88%,transparent);backdrop-filter:blur(10px) saturate(1.1);border-top:1px solid var(--line)}.save-bar-inner{padding:12px 40px 12px calc(var(--sidebar-w) + 40px);display:flex;align-items:center;gap:14px;max-width:100%}.save-meta{font-family:var(--mono);font-size:12px;color:var(--dim);margin-right:auto;display:flex;align-items:center;gap:8px}.save-meta .dot{width:7px;height:7px;border-radius:999px;background:var(--warn);box-shadow:0 0 0 3px color-mix(in oklab,var(--warn) 18%,transparent)}.save-meta.clean .dot{background:var(--ok);box-shadow:0 0 0 3px var(--accent-soft)}@media (max-width:880px){.topbar{padding:0 12px;gap:10px}.hamburger{display:inline-flex}.tb-ver,.tb-sep,.tb-crumb{display:none}.acc-pick .lab{display:none}.workspace{grid-template-columns:1fr}.sidebar{position:fixed;top:var(--topbar-h);left:0;width:min(280px,84vw);height:calc(100vh - var(--topbar-h));height:calc(100dvh - var(--topbar-h));overflow-y:auto;z-index:46;border-right:1px solid var(--line);border-bottom:0;box-shadow:var(--shadow-pop);transform:translateX(-102%);transition:transform 220ms ease}html.nav-open .sidebar{transform:none}.nav-scrim{display:block;position:fixed;left:0;right:0;top:var(--topbar-h);bottom:0;z-index:45;background:rgba(20,16,8,0.42);opacity:0;visibility:hidden;transition:opacity 200ms ease,visibility 200ms ease}html.nav-open .nav-scrim{opacity:1;visibility:visible}.content{padding:24px 18px 130px}.save-bar-inner{padding:11px 16px}.save-meta .txt{display:none}}@media (max-width:560px){.page-h1{font-size:22px}.card{padding:18px 16px}.page-actions .btn{flex:1;justify-content:center}}@media (max-width:410px){.topbar{gap:8px;padding:0 10px}.tb-brand{gap:7px}.tb-right{gap:8px}.mode-toggle button{padding:5px 9px;font-size:11px}.acc-sw{width:20px;height:20px}}@media (max-width:360px){.tb-name{display:none}.acc-pick{gap:4px}.mode-toggle button{font-size:0;gap:0;padding:6px 8px}}[hidden]{display:none!important})CSS";

// ============================================================================
//  PORTAL_JS - served verbatim from /portal.js (no %TOKEN% substitution).
//  Reads runtime config from window.SOLED (emitted inline in PAGE_HTML).
// ============================================================================
static const char PORTAL_JS[] PROGMEM = R"JS(
(function () {
'use strict';
var $  = function (s, r) { return (r || document).querySelector(s); };
var $$ = function (s, r) { return Array.prototype.slice.call((r || document).querySelectorAll(s)); };
var CFG = window.SOLED || {};
var navToggle = $('#navToggle'), navScrim = $('#navScrim');
function setNav(open) {
document.documentElement.classList.toggle('nav-open', open);
if (navToggle) navToggle.setAttribute('aria-expanded', open ? 'true' : 'false');
}
function closeNav() { setNav(false); }
if (navToggle) navToggle.addEventListener('click', function () { setNav(!document.documentElement.classList.contains('nav-open')); });
if (navScrim) navScrim.addEventListener('click', closeNav);
document.addEventListener('keydown', function (e) { if (e.key === 'Escape') closeNav(); });
var navItems = $$('.nav-item');
var pages = $$('.page');
var crumb = $('#crumb');
function showPage(key) {
pages.forEach(function (p) { p.classList.toggle('active', p.dataset.page === key); });
navItems.forEach(function (n) { n.classList.toggle('active', n.dataset.nav === key); });
var active = navItems.filter(function (n) { return n.dataset.nav === key; })[0];
if (active && crumb) crumb.textContent = active.textContent.trim();
window.scrollTo(0, 0);
closeNav();
try { localStorage.setItem('soled_section', key); } catch (e) {}
}
navItems.forEach(function (n) { n.addEventListener('click', function () { showPage(n.dataset.nav); }); });
try { var s = localStorage.getItem('soled_section'); if (s && $('[data-page="' + s + '"]:not([hidden])')) showPage(s); } catch (e) {}
var accSw = $$('.acc-sw');
function setAccent(acc) {
document.documentElement.setAttribute('data-accent', acc);
accSw.forEach(function (b) { b.classList.toggle('on', b.dataset.acc === acc); });
try { localStorage.setItem('soled_accent', acc); } catch (e) {}
}
accSw.forEach(function (b) { b.addEventListener('click', function () { setAccent(b.dataset.acc); }); });
try { var a = localStorage.getItem('soled_accent'); if (a) setAccent(a); } catch (e) {}
var modeBtns = $$('.mode-toggle button');
function setMode(mode) {
document.documentElement.setAttribute('data-mode', mode);
modeBtns.forEach(function (b) { b.classList.toggle('on', b.dataset.mode === mode); });
var meta = $('meta[name="theme-color"]'); if (meta) meta.setAttribute('content', mode === 'dark' ? '#161512' : '#f4f0e7');
try { localStorage.setItem('soled_mode', mode); } catch (e) {}
}
modeBtns.forEach(function (b) { b.addEventListener('click', function () { setMode(b.dataset.mode); }); });
try { var m = localStorage.getItem('soled_mode'); if (m) setMode(m); } catch (e) {}
var saveMeta = $('#saveMeta');
function markDirty() { if (saveMeta) { saveMeta.classList.remove('clean'); $('.txt', saveMeta).textContent = 'Unsaved changes'; } }
function markClean(txt) { if (saveMeta) { saveMeta.classList.add('clean'); $('.txt', saveMeta).textContent = txt || 'All saved'; } }
var form = $('#cfgForm');
form.addEventListener('input', markDirty);
form.addEventListener('change', markDirty);
function fmtRange(inp) {
var span = $('.range-val[data-for="' + inp.id + '"]');
if (!span) return;
var suf = inp.dataset.suffix || '';
if (inp.dataset.pct) { span.textContent = Math.round((inp.value / 255) * 100) + '%'; return; }
var div = parseFloat(inp.dataset.div || '1');
var fixed = parseInt(inp.dataset.fixed || '0', 10);
span.textContent = (inp.value / div).toFixed(fixed) + suf;
}
$$('input[type="range"]').forEach(function (inp) { fmtRange(inp); inp.addEventListener('input', function () { fmtRange(inp); }); });
var ledSlider = $('#ledBrightness'), ledTimer = null;
if (ledSlider) ledSlider.addEventListener('input', function () { clearTimeout(ledTimer); ledTimer = setTimeout(function () { fetch('/api/led/brightness?raw=1&save=0&value=' + ledSlider.value).catch(function () {}); }, 120); });
function toggle(el, on) { if (el) el.style.display = on ? '' : 'none'; }
var nightChk = $('#nightEnabled');
if (nightChk) { var fn = function () { toggle($('#nightFields'), nightChk.checked); }; nightChk.addEventListener('change', fn); fn(); }
var staticSel = $('#useStaticIP');
if (staticSel) { var fs = function () { toggle($('#staticFields'), staticSel.value === '1'); }; staticSel.addEventListener('change', fs); fs(); }
var refSel = $('#refreshRateMode');
if (refSel) { var fr = function () { toggle($('#refreshRateFields'), refSel.value === '1'); }; refSel.addEventListener('change', fr); fr(); }
var lifeSmall = $('#lifeSmallClock');
if (lifeSmall) { var fl = function () { toggle($('#lifePosFields'), lifeSmall.checked); }; lifeSmall.addEventListener('change', fl); fl(); }
var marioEnc = $('#marioIdleEncounters');
if (marioEnc) { var fe = function () { toggle($('#marioEncFields'), marioEnc.checked); }; marioEnc.addEventListener('change', fe); fe(); }
var STYLE_PANELS = { '0':'marioSettings','1':'standardSettings','2':'largeSettings','30':'roomSettings','3':'spaceSettings','4':'spaceSettings','5':'pongSettings','6':'pacmanSettings','7':'snakeSettings','8':'tetrisSettings','9':'cycleSettings','10':'asteroidsSettings','11':'dinoSettings','14':'weatherSettings','16':'tronSettings','18':'lifeSettings','19':'dragonSettings' };
var ALL_PANELS = ['standardSettings','largeSettings','roomSettings','marioSettings','spaceSettings','pongSettings','pacmanSettings','snakeSettings','tetrisSettings','asteroidsSettings','dinoSettings','weatherSettings','tronSettings','lifeSettings','dragonSettings','cycleSettings'];
var clockStyle = $('#clockStyle');
function syncClockPanels() {
ALL_PANELS.forEach(function (id) { var el = document.getElementById(id); if (el) el.style.display = 'none'; });
var show = STYLE_PANELS[clockStyle.value];
if (show) { var e = document.getElementById(show); if (e) e.style.display = ''; }
}
if (clockStyle) { clockStyle.addEventListener('change', syncClockPanels); syncClockPanels(); }
var cycleInput = $('#cycleConfig'), cycleRows = $('#cycleRows');
var cycleNames = {0:'Mario',1:'Standard',2:'Large',3:'Space Invaders',5:'Arkanoid',6:'Pac-Man',7:'Snake',8:'Tetris',10:'Asteroids',11:'Dino Runner',14:'Weather',16:'TRON',18:'Game of Life',19:'Dragon Ball',30:'Room'};
if (cycleInput && cycleRows) {
var cycleItems = cycleInput.value.split(',').map(function (v) { var p = v.split(':'); return { id: Number(p[0]), seconds: Number(p[1]), enabled: Number(p[1]) > 0 }; });
Object.keys(cycleNames).forEach(function (k) { var id = Number(k); if (!cycleItems.some(function (v) { return v.id === id; })) cycleItems.push({ id: id, seconds: 300, enabled: false }); });
function saveCycle() { cycleInput.value = cycleItems.map(function (v) { return v.id + ':' + (v.enabled ? v.seconds : 0); }).join(','); cycleInput.dispatchEvent(new Event('change', { bubbles: true })); }
function drawCycle() {
cycleRows.innerHTML = '';
cycleItems.forEach(function (v, i) {
var row = document.createElement('div'); row.style.cssText = 'display:flex;align-items:center;gap:8px;margin:8px 0;flex-wrap:wrap';
var check = document.createElement('input'); check.type = 'checkbox'; check.checked = v.enabled; check.setAttribute('aria-label', 'Include ' + cycleNames[v.id]);
check.onchange = function () { v.enabled = check.checked; if (!v.seconds) v.seconds = 300; saveCycle(); }; row.appendChild(check);
var label = document.createElement('span'); label.textContent = cycleNames[v.id]; label.style.minWidth = '125px'; row.appendChild(label);
var duration = document.createElement('input'); duration.type = 'number'; duration.min = 5; duration.max = 3600; duration.value = v.seconds || 300; duration.style.width = '88px'; duration.setAttribute('aria-label', cycleNames[v.id] + ' seconds');
duration.onchange = function () { v.seconds = Math.max(5, Math.min(3600, Number(duration.value) || 300)); duration.value = v.seconds; saveCycle(); }; row.appendChild(duration);
var unit = document.createElement('span'); unit.textContent = 'seconds'; row.appendChild(unit);
var src = $('#readings' + v.id);
var lab = document.createElement('label'); lab.style.cssText = 'display:flex;align-items:center;gap:6px;min-width:92px'; row.appendChild(lab);
if (src) { var rc = document.createElement('input'); rc.type = 'checkbox'; rc.checked = src.checked; rc.onchange = function () { src.checked = rc.checked; markDirty(); }; lab.appendChild(rc); lab.appendChild(document.createTextNode('Readings')); }
[-1, 1].forEach(function (d) { var b = document.createElement('button'); b.type = 'button'; b.className = 'btn'; b.textContent = d < 0 ? 'Up' : 'Down'; b.disabled = i + d < 0 || i + d >= cycleItems.length; b.onclick = function () { var other = cycleItems[i + d]; cycleItems[i + d] = v; cycleItems[i] = other; saveCycle(); drawCycle(); }; row.appendChild(b); });
cycleRows.appendChild(row);
});
}
drawCycle();
if (clockStyle) clockStyle.addEventListener('change', drawCycle);
}
$('#haNextBtn').addEventListener('click', function () { fetch('/api/screen/next').then(refreshHa).catch(function () {}); });
var HA_TEXT = { not_configured: 'not set up', waiting: 'waiting', ok: 'connected', no_connection: 'no connection', bad_token: 'token rejected', unknown_entity: 'entity not found', bad_reply: 'bad reply', bad_login: 'login refused' };
function refreshHa() {
if (!$('.page.active[data-page="ha"], .page.active[data-page="display"]')) return;
fetch('/api/status').then(function (r) { return r.json(); }).then(function (d) {
[['Room', d.haStatus], ['Printer', d.haPrinterStatus], ['Media', d.haMediaStatus], ['Lights', d.haLightsStatus]].forEach(function (x) {
var t = HA_TEXT[x[1]] || '';
if (x[0] === 'Lights' && x[1] === 'waiting' && !d.sleepHours) t = 'checked at night';
$('#ha' + x[0] + 'Tag').textContent = t;
});
var mqtt = d.mqttStatus !== 'not_configured';
$('#mqttTag').textContent = HA_TEXT[d.mqttStatus] || '';
toggle($('#nightCard'), !mqtt); toggle($('#nightMqttNote'), mqtt);
if (mqtt) $('#haLightsTag').textContent = 'replaced by MQTT';
// Not sent along when it is disabled: it would undo what Home Assistant has set since
var br = $('#displayBrightness'); br.disabled = mqtt; toggle(br.closest('.field'), !mqtt); toggle($('#brightMqttNote'), mqtt);
}).catch(function () {});
}
setInterval(refreshHa, 3000);
refreshHa();
var wgBtn = $('#weatherGeoBtn');
if (wgBtn) wgBtn.addEventListener('click', function () {
var q = $('#weatherCity').value.trim(); if (!q) return;
var st = $('#weatherGeoStatus'); st.textContent = 'Searching...';
fetch('https://geocoding-api.open-meteo.com/v1/search?count=1&name=' + encodeURIComponent(q))
.then(function (r) { return r.json(); })
.then(function (d) {
if (d.results && d.results.length) {
var g = d.results[0];
['weatherLat', 'weatherLon'].forEach(function (id, i) { var el = $('#' + id); el.value = (i ? g.longitude : g.latitude).toFixed(4); el.dispatchEvent(new Event('input', { bubbles: true })); });
st.textContent = 'Found: ' + g.name + (g.admin1 ? ', ' + g.admin1 : '') + (g.country ? ', ' + g.country : '') + '. Save to apply.';
} else { st.textContent = 'No match found. Try a bigger nearby city.'; }
})
.catch(function () { st.textContent = 'Lookup failed (no internet?). Enter the coordinates manually.'; });
});
var dn = $('#deviceName');
if (dn) dn.addEventListener('input', function () {
var v = dn.value.toLowerCase() || 'smalloled';
var hp = $('#hostPreview'); if (hp) hp.textContent = v;
var sh = $('#srHost'); if (sh) sh.textContent = v;
});
form.addEventListener('submit', function (e) {
e.preventDefault();
var btn = $('#saveBtn'); var orig = btn.textContent;
btn.disabled = true; btn.textContent = 'Saving...';
var body = new URLSearchParams(new FormData(form));
fetch('/save', { method: 'POST', headers: { 'Content-Type': 'application/x-www-form-urlencoded', 'X-SmallOLED': '1' }, body: body })
.then(function (r) { return r.json(); })
.then(function (d) {
btn.disabled = false; btn.textContent = orig;
if (d.success) {
markClean('Saved');
if (d.networkChanged) {
alert('Network settings changed. The device is restarting - you may need to reconnect at the new IP address.');
setTimeout(function () { window.location.href = '/'; }, 3000);
}
} else { alert(d.message || 'Error saving settings.'); }
})
.catch(function (err) { btn.disabled = false; btn.textContent = orig; alert('Error saving settings: ' + err); });
});
$('#resetBtn').addEventListener('click', function () {
if (!confirm('Have you exported a backup of your settings?\n\nUse "Export config" first if not.\n\nOK to continue with factory reset, Cancel to go back.')) return;
if (!confirm('ARE YOU SURE?\n\nThis permanently erases ALL settings:\n- WiFi credentials\n- Display & clock config\n- Network settings\n\nThe device restarts into AP setup mode. This cannot be undone.')) return;
fetch('/reset', { method: 'POST', headers: { 'X-SmallOLED': '1' } }).then(function (r) { if (!r.ok) throw new Error('HTTP ' + r.status); return r.text(); })
.then(function (t) { document.open(); document.write(t); document.close(); })
.catch(function (err) { alert('Factory reset failed: ' + err); });
});
$('#exportBtn').addEventListener('click', function () {
fetch('/api/export').then(function (r) { return r.json(); }).then(function (data) {
var blob = new Blob([JSON.stringify(data, null, 2)], { type: 'application/json' });
var url = URL.createObjectURL(blob);
var a = document.createElement('a'); a.href = url; a.download = 'smalloled-config.json';
document.body.appendChild(a); a.click(); document.body.removeChild(a); URL.revokeObjectURL(url);
}).catch(function (err) { alert('Error exporting configuration: ' + err); });
});
var ntpBtn = $('#ntpTestBtn');
if (ntpBtn) ntpBtn.addEventListener('click', function () {
var res = $('#ntpTestResult');
function esc(x) { return String(x).replace(/[&<>"]/g, function (c) { return { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]; }); }
var jobs = [{ label: 'Primary', srv: ($('#ntpServer1').value || '').trim() || 'pool.ntp.org' }];
var sec = ($('#ntpServer2').value || '').trim();
if (sec) jobs.push({ label: 'Secondary', srv: sec });
var lines = [];
ntpBtn.disabled = true; res.style.color = ''; res.textContent = 'Testing...';
function run(i) {
if (i >= jobs.length) { res.innerHTML = lines.join('<br>'); ntpBtn.disabled = false; return; }
var j = jobs[i];
fetch('/api/ntptest?server=' + encodeURIComponent(j.srv)).then(function (r) { return r.json(); }).then(function (d) {
if (d.success) lines.push('<span style="color:#3fb950">OK</span> ' + j.label + ' (' + esc(j.srv) + ') &middot; ' + esc(d.time) + ' UTC');
else lines.push('<span style="color:#f85149">no response</span> ' + j.label + ' (' + esc(j.srv) + ')');
}).catch(function () { lines.push('<span style="color:#f85149">test failed</span> ' + j.label + ' (' + esc(j.srv) + ')'); })
.then(function () { run(i + 1); });
}
run(0);
});
$('#importBtn').addEventListener('click', function () { $('#importFile').click(); });
$('#importFile').addEventListener('change', function (ev) {
var file = ev.target.files[0]; if (!file) return;
var reader = new FileReader();
reader.onload = function (e) {
var cfg;
try { cfg = JSON.parse(e.target.result); } catch (err) { alert('Invalid configuration file: ' + err); return; }
fetch('/api/import', { method: 'POST', headers: { 'Content-Type': 'application/json', 'X-SmallOLED': '1' }, body: JSON.stringify(cfg) })
.then(function (r) { return r.json(); })
.then(function (d) {
if (d.success) { alert('Configuration imported. Reloading...'); location.reload(); }
else { alert('Error importing configuration: ' + d.message); }
})
.catch(function (err) { alert('Error importing configuration: ' + err); });
};
reader.readAsText(file);
});
var drop = $('#otaDrop'), otaFile = $('#otaFile');
$('#otaBrowse').addEventListener('click', function () { otaFile.click(); });
otaFile.addEventListener('change', function () { if (otaFile.files[0]) doUpload(otaFile.files[0]); });
['dragenter', 'dragover'].forEach(function (ev) { drop.addEventListener(ev, function (e) { e.preventDefault(); drop.classList.add('drag'); }); });
['dragleave', 'drop'].forEach(function (ev) { drop.addEventListener(ev, function (e) { e.preventDefault(); drop.classList.remove('drag'); }); });
drop.addEventListener('drop', function (e) { var f = e.dataTransfer.files[0]; if (f) doUpload(f); });
function doUpload(file) {
if (!file.name || file.name.slice(-4) !== '.bin') { alert('Please select a valid .bin firmware file.'); return; }
var prog = $('#otaProgress'), fill = $('#otaFill'), pct = $('#otaPct');
prog.classList.add('show'); fill.style.width = '0%'; pct.textContent = 'Uploading ' + file.name + '... 0%';
var xhr = new XMLHttpRequest();
xhr.upload.addEventListener('progress', function (e) {
if (e.lengthComputable) { var p = Math.round((e.loaded / e.total) * 100); fill.style.width = p + '%'; pct.textContent = 'Uploading ' + file.name + '... ' + p + '%'; }
});
xhr.addEventListener('load', function () {
if (xhr.status === 200) { fill.style.width = '100%'; pct.textContent = '✓ Written - rebooting device...'; setTimeout(function () { window.location.href = '/'; }, 8000); }
else { pct.textContent = (xhr.responseText || 'Upload failed - please try again.'); }
});
xhr.addEventListener('error', function () { pct.textContent = 'Upload error - please try again.'; });
var fd = new FormData(); fd.append('firmware', file);
xhr.open('POST', '/update'); xhr.setRequestHeader('X-SmallOLED', '1'); xhr.send(fd);
}
// Updates come from the firmware branch on GitHub. This page looks for them and
// installs through the upload above; the device does the same by itself at night.
(function () {
var text = $('#updText'), btn = $('#updInstall'), chk = $('#updCheck'), badge = $('#tbNew'), online = '', dev = {};
function vparts(v) { return /^\s*v?\d+\.\d+\.\d+\s*$/.test(v) ? String(v).trim().replace(/^v/, '').split('.').map(Number) : null; }
function isNewer(tag, cur) { var a = vparts(tag), b = vparts(cur); if (!a || !b) return false; for (var i = 0; i < 3; i++) if (a[i] !== b[i]) return a[i] > b[i]; return false; }
function ago(s) { return s < 90 ? 'just now' : s < 5400 ? Math.round(s / 60) + ' minutes ago' : Math.round(s / 3600) + ' hours ago'; }
function show() {
var latest = isNewer(dev.latest || '', online || '0.0.0') ? dev.latest : online, fresh = latest && isNewer(latest, CFG.ver), t;
if (dev.state === 'installing') t = 'Installing version ' + dev.latest + '... ' + dev.progress + '%';
else if (fresh) t = 'Version ' + latest + ' is available.' + (dev.skipped ? ' It was installed automatically before but did not run, so the device went back.' : dev.auto ? ' It installs by itself tonight, or now with the button.' : '');
else if (latest) t = 'You have the newest version.';
else t = 'No version found on GitHub.';
if (dev.state === 'failed') t += ' The device itself reports: ' + dev.error + '.';
else if (dev.state === 'checking') t += ' The device is looking...';
else if (dev.checkedSeconds != null) t += ' The device last looked ' + ago(dev.checkedSeconds) + '.';
text.textContent = t;
btn.hidden = !fresh || dev.state === 'installing'; btn.dataset.v = latest;
badge.hidden = !fresh; badge.textContent = latest + ' available';
}
function askDevice() { return fetch('/api/update').then(function (r) { return r.json(); }).then(function (d) { dev = d; show(); }).catch(function () {}); }
function askGitHub() { return fetch(CFG.upd + 'version.txt', { cache: 'no-store' }).then(function (r) { if (!r.ok) throw 0; return r.text(); }).then(function (v) { online = vparts(v) ? v.trim() : ''; show(); }).catch(function () { show(); }); }
badge.addEventListener('click', function () { showPage('firmware'); });
chk.addEventListener('click', function () {
chk.disabled = true; askGitHub();
fetch('/api/update/check', { method: 'POST', headers: { 'X-SmallOLED': '1' } }).catch(function () {});
var n = 0, t = setInterval(function () { askDevice().then(function () { if (++n > 10 || (n > 1 && dev.state !== 'checking')) { clearInterval(t); chk.disabled = false; } }); }, 2000);
});
btn.addEventListener('click', function () {
var v = btn.dataset.v; btn.disabled = true; btn.textContent = 'Downloading...';
fetch(CFG.upd + 'v' + v + '/' + CFG.updFile).then(function (r) { if (!r.ok) throw new Error('GitHub answered ' + r.status); return r.blob(); })
.then(function (b) { btn.textContent = 'Install'; btn.disabled = false; doUpload(new File([b], CFG.updFile)); })
.catch(function (e) { btn.textContent = 'Install'; btn.disabled = false; alert('Could not download the update: ' + e.message); });
});
askDevice().then(askGitHub);
setInterval(function () { if ($('.page.active[data-page="firmware"]') && !chk.disabled) askDevice(); }, 10000);
})();
function fmtUptime(sec) {
var d = Math.floor(sec / 86400), h = Math.floor((sec % 86400) / 3600), m = Math.floor((sec % 3600) / 60), s = sec % 60;
function p2(n) { return (n < 10 ? '0' : '') + n; }
return (d > 0 ? d + 'd ' : '') + p2(h) + ':' + p2(m) + ':' + p2(s);
}
function setOnline(on) {
var led = $('#srLed'), title = $('#srTitle');
if (led) { led.classList.toggle('online', on); led.classList.toggle('offline', !on); }
if (title) title.textContent = on ? 'Online' : 'Not responding';
}
function refreshStatus() {
fetch('/api/info').then(function (r) { return r.json(); }).then(function (d) {
if (d.ip) { var e = $('#srIp'); if (e) e.textContent = d.ip; }
if (d.hostname) { var h = $('#srHost'); if (h) h.textContent = String(d.hostname).replace(/\.local$/, ''); }
if (typeof d.uptime === 'number') { var u = $('#srUptime'); if (u) u.textContent = fmtUptime(d.uptime); }
if (typeof d.rssi === 'number') { var rs = $('#srRssi'); if (rs) rs.textContent = d.rssi + ' dBm'; }
if (typeof d.freeHeap === 'number') { var fh = $('#fwHeap'); if (fh) fh.textContent = (d.freeHeap / 1024).toFixed(1) + ' KB'; }
setOnline(true);
}).catch(function () { setOnline(false); });
}
refreshStatus();
setInterval(refreshStatus, 5000);
})();
)JS";
