=====================================================================
 DMET B402 - Assignment 2 : 3D Christmas Market (snowy evening)
=====================================================================

HOW TO RUN
  Open OpenGL3DTemplate.sln in Visual Studio, choose Debug | x86 (Win32),
  then Build and Run (F5). If VS asks to "Retarget projects", accept it.
  The "sounds" folder must stay next to the .cpp file (the project folder).

CONTROLS
  Arrow keys ...... walk the visitor (relative to the camera direction)
  W / S ........... camera forward / backward   (Follow view: zoom in/out)
  A / D ........... camera left / right
  Q / E ........... camera up / down
  J / L ........... look left / right
  I / K ........... look up / down
  1 / 2 / 3 ....... Front / Side / Top view
  4 ............... Follow-the-visitor view
  SPACE ........... start / stop ALL animations
  R ............... reset the visitor to the entrance
  H ............... show / hide help text
  ESC ............. quit

REQUIREMENTS -> WHERE IN THE CODE (OpenGL3DTemplate.cpp)
  Market square + 3 bounded sides ... drawGround, drawHouse/drawBoundaries
                                      (back, left, right: houses = cubes + cones;
                                       front: drawFence = cylinders, spheres, cubes, cones)
  3 different stalls ................ drawStall(type 0/1/2): gingerbread / mulled wine /
                                      ornaments - different roof colours, goods and signs
  Christmas tree .................... drawChristmasTree (cylinders, disks, cones, tori,
                                      spheres, cubes)
  Carousel (hierarchy, 6 seats) ..... drawCarousel + drawHorse
  Other market objects .............. drawPyramid, drawSnowman, drawSleigh,
                                      drawLampPost, drawStringLights
  Visitor ........................... drawVisitor (own design: kid with bobble hat)
  Falling snow ...................... snow[] + updateSnow / drawSnow (GL_POINTS)
  Camera (gluPerspective) ........... Reshape, Camera struct, updateCamera, set*View
  Visitor movement / no leaving ..... updateVisitor, isBlocked, obstacles[]

ANIMATIONS (toggled together with SPACE)
  Carousel ........ platform ROTATES, horses move up/down (TRANSLATION)
  Tree ............ star spins (ROTATION) + pulses (SCALING), ornaments COLOUR change
  Pyramid ......... tiers + propeller rotate, candle flames flicker (scaling)
  Gingerbread ..... sign swings (rotation)
  Mulled wine ..... teapot pours (rotation), steam rises and grows (translation+scaling)
  Ornaments ....... baubles pulse (scaling) and change colour
  Snowman ......... hat bounces (translation), arm waves (rotation)
  Sleigh .......... gifts pulse (scaling)
  Lamp posts ...... light flickers (colour change)
  String lights ... colours chase along the wire (colour change)
  Snow ............ always falls; a flake that reaches the ground restarts at the top
  Visitor ......... arms and legs swing while walking

BONUS: SOUND
  sounds/music.wav ........ background music, loops from program start (MCI)
  sounds/anim_start.wav ... animations start
  sounds/anim_stop.wav .... animations stop
  sounds/view_switch.wav .. camera switched to a preset view (keys 1-4)
  The included files are simple placeholders (a synthesized public-domain
  "Jingle Bells" and chimes). Replace them with any .wav files of the same name.

SUBMISSION REMINDER
  Zip the project as "<Team Name>.zip" and DO NOT include the .sln file.
