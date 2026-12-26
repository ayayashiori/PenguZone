-- ADVANCED GRAPHICS (PC): the offline port's own graphics settings, opened from a button on the game's Graphics
-- settings page or with F10 anywhere. Run by runtime/lab_offline.c about 5 times a second; the native side passes
-- the current values (WZM_CFG, from runtime/gfx_settings.c) and whether F10 was pressed (WZM_TOGGLE), and applies
-- the "set:key=value" lines this returns (one per change; "log:..." lines are only logged).
local G=rawget(_G,'ProjectWZMGfx')
if not G or G.v~=2 then
 G={v=2,pending={},cfg={},log={}}
 rawset(_G,'ProjectWZMGfx',G)
 -- [modeicon] MP.GetGameTypeImage names icons that are not in 3.10's files for many modes: a white box next to the score, in the
 -- start banner and on the round end screen (2026-12-22). The older set icon_mp_mode_* is there: ask for that one instead
 do local reg=RegisterMaterial
  local M={ffa='icon_mp_mode_ffa',gungame='icon_mp_mode_gungame',infected='icon_mp_mode_infected',gunfight='icon_mode_mp_arena',ctf='icon_mp_mode_ctf',
   grind='icon_mp_mode_grind',hq='icon_mp_mode_hq',control='icon_mp_mode_reinforce',cyber='icon_mp_mode_cyber',demolition='icon_mp_mode_snd',
   dz='icon_mp_mode_hq',prisoner_rescue='icon_mp_mode_hvt'}
  local N={} for k,v in pairs(M) do N['icon_mode_mp_'..k]=v end
  if type(reg)=='function' then pcall(rawset,_G,'RegisterMaterial',function(m,...) return reg(N[m] or m,...) end) end
 end
 local function onoff(restart) return {{1,'ON'},{0,'OFF'}} end
 local R='AFTER RESTART'
 G.tabs={
  {name='DISPLAY',rows={
   {key='render_scale',label='RENDER RESOLUTION',opts={{0,'GAME'},{50,'50%'},{67,'67%'},{75,'75%'},{85,'85%'},{100,'100%'}}},
   {key='upscaler',label='UPSCALER',opts={{'fsr1','FSR 1'},{'linear','BILINEAR'}}},
   {key='fsr_sharpness',label='FSR SHARPNESS',opts={{0,'MAX'},{0.25,'HIGH'},{0.5,'MEDIUM'},{1,'LOW'},{2,'MIN'}}},
   {key='fps_limit',label='FRAME RATE LIMIT',opts={{0,'GAME'},{30,'30'},{60,'60'},{90,'90'},{120,'120'},{144,'144'},{240,'240'},{1000,'UNLIMITED'}}},
   {key='vsync',label='V-SYNC',note=R,opts={{1,'ON'},{0,'OFF'}}},
   {key='frame_pacing',label='FRAME PACING',opts={{0,'DIRECT WHEN LIMITED'},{1,'ALWAYS THE GAME\'S'}}},
   {key='overlay',label='PERFORMANCE OVERLAY',opts=onoff()},
   {key='menu_style',label='MAIN MENU STYLE',note=R,opts={{'pc','PC'},{'mobile','MOBILE (GAME)'}}},
   {key='menu_bg',label='MAIN MENU BACKGROUND',opts={{0,'3D SCENE'},{1,'PICTURE'}}},
   {key='hud_style',label='IN-MATCH HUD',opts={{'console','CONSOLE (MW2)'},{'mobile','MOBILE (TOUCH)'}}},
   {key='game_fov',label='FIELD OF VIEW',opts={{-1,'GAME'},{60,'60'},{70,'70'},{80,'80'},{90,'90'},{100,'100'},{110,'110'},{120,'120'}}},
  }},
  {name='IMAGE',rows={
   {key='engine_upscaler',label='ENGINE UPSCALER',opts={{-1,'GAME'},{0,'OFF'},{2,'CAS SHARPEN'},{3,'FSR 1'},{4,'FSR 2'}}},
   {key='upscale_quality',label='UPSCALING QUALITY',opts={{-1,'GAME'},{0,'ULTRA PERF.'},{1,'PERFORMANCE'},{2,'BALANCED'},{3,'QUALITY'},{4,'ULTRA QUALITY'},{6,'NATIVE'}}},
   {key='aa_mode',label='ANTI-ALIASING',opts={{-1,'GAME'},{0,'OFF'},{1,'SMAA 1X'},{2,'SMAA T2X'},{3,'FILMIC SMAA T2X'}}},
   {key='smaa_quality',label='SMAA QUALITY',opts={{-1,'GAME'},{0,'VERY LOW'},{1,'LOW'}}},
   {key='colorblind',label='COLOUR-BLIND FILTER',opts={{-1,'OFF'},{1,'PROTANOPE'},{2,'DEUTERANOPE'},{3,'TRITANOPE'}}},
  }},
  {name='DETAIL',rows={
   {key='game_visual_quality',label='RENDER PRESET',opts={{-1,'GAME'},{0,'PEAK'},{1,'V. HIGH'},{2,'HIGH'},{3,'MEDIUM'},{4,'LOW'},{5,'V. LOW'}}},
   {key='texture_quality',label='TEXTURE QUALITY',note=R,opts={{0,'LOW'},{1,'MEDIUM'},{2,'HIGH'}}},
   -- streamed high-detail textures / models from the game's CDN (runtime/shims_io.c texture_dl_on; launcher > Game)
   {key='texture_dl',label='TEXTURE DOWNLOAD',opts={{1,'ALL (LAUNCHER)'},{2,'WHILE PLAYING'},{0,'OFF (LOWER DETAIL)'}}},
   {key='shader_quality',label='SHADER QUALITY',note=R,opts={{-1,'GAME'},{0,'DEFAULT'},{1,'MEDIUM'},{2,'LOW'}}},
   {key='lighting',label='DETAIL LEVEL',opts={{-1,'GAME'},{4,'NORMAL'},{5,'HIGH'},{6,'EXTRA'},{7,'ULTRA'}}},
   {key='shadow_cascades',label='SHADOW CASCADES',opts={{-1,'GAME'},{0,'1'},{1,'1-2'},{2,'2-3'}}},
   {key='texture_filter',label='TEXTURE FILTERING',opts={{-1,'GAME'},{1,'BILINEAR'},{2,'2X'},{3,'4X'},{4,'8X'},{5,'16X'}}},
   {key='anisotropy',label='ANISOTROPY OVERRIDE',note=R,opts={{0,'OFF'},{2,'2X'},{4,'4X'},{8,'8X'},{16,'16X'}}},
   {key='game_shadow_quality',label='SHADOW QUALITY',opts={{-1,'GAME'},{0,'LOW'},{1,'MEDIUM'},{2,'HIGH'}}},
   {key='shadows_off',label='SHADOWS',note=R,opts={{0,'ON'},{1,'OFF (FASTER)'}}},
   {key='gun_shader',label='SHORT GUN SHADER',note=R,opts={{1,'ON'},{0,'OFF'}}},
   {key='ao_mode',label='AMBIENT OCCLUSION',opts={{-1,'GAME'},{0,'OFF'},{1,'GTAO'},{2,'MDAO'},{3,'GTAO + MDAO'}}},
   {key='ao_quality',label='AO QUALITY',opts={{-1,'GAME'},{0,'LOW'},{1,'MEDIUM'},{2,'HIGH'},{3,'ULTRA'}}},
   {key='reflections',label='WATER REFLECTIONS',opts={{-1,'GAME'},{0,'OFF'},{1,'DEPTH'},{2,'DEPTH + SSR'}}},
  }},
  {name='MOUSE',sub='KEYBOARD + MOUSE IN A MATCH. 1:1 MOUSE AIM ON MODERN WARFARE II\'S SENSITIVITY SCALE. IN MENUS THE MOUSE CLICKS.',rows={
   {key='keyboard_mouse',label='KEYBOARD + MOUSE',opts=onoff()},
   {key='mouse_aim',label='MOUSE AIM',opts={{'direct','1:1 (DIRECT)'},{'stick','STICK EMULATION'}}},
   {key='mouse_sensitivity',label='MOUSE SENSITIVITY',opts={{0.25,'0.25'},{0.5,'0.5'},{0.75,'0.75'},{1,'1.0'},{1.25,'1.25'},{1.5,'1.5'},{2,'2.0'},{3,'3.0'},{4,'4.0'}}},
   {key='mouse_sensitivity_y',label='VERTICAL SENSITIVITY',opts={{0.5,'0.5X'},{0.75,'0.75X'},{1,'1X'},{1.25,'1.25X'},{1.5,'1.5X'}}},
   {key='mouse_smoothing',label='MOUSE SMOOTHING',opts={{0,'OFF'},{10,'10 MS'},{25,'25 MS'},{50,'50 MS'}}},
   {key='invert_y',label='INVERT VERTICAL',opts={{0,'OFF'},{1,'ON'}}},
   {key='aim_toggle',label='AIM DOWN SIGHTS',opts={{0,'HOLD'},{1,'TOGGLE'}}},
   {key='kbm_prompts',label='BUTTON PROMPTS',opts={{1,'YOUR KEYS'},{0,'CONTROLLER BUTTONS'}}},
   {key='switch_layout',label='SWITCH PRO BUTTONS',opts={{'label','AS PRINTED (A = A)'},{'position','XBOX POSITIONS'}}},
   {key='pad_pointer',label='CONTROLLER IN GAME MENUS',opts={{0,'D-PAD FOCUS'},{1,'POINTER'}}},
  }},
  {name='KEYS',sub='SET REPLACES, ADD ADDS ONE MORE (UP TO 4), RESET RESTORES THE DEFAULT. ESC CANCELS.',rows={
   {kb='move_forward',label='MOVE FORWARD'},{kb='move_back',label='MOVE BACK'},{kb='move_left',label='MOVE LEFT'},{kb='move_right',label='MOVE RIGHT'},
   {kb='fire',label='FIRE'},{kb='aim',label='AIM DOWN SIGHTS'},{kb='jump',label='JUMP'},{kb='crouch',label='CROUCH / SLIDE'},
   {kb='prone',label='PRONE'},{kb='sprint',label='SPRINT'},{kb='interact',label='INTERACT / USE'},{kb='reload',label='RELOAD'},{kb='switch_weapon',label='SWITCH WEAPON'},{kb='tactical',label='TACTICAL'},
   {kb='lethal',label='LETHAL'},{kb='melee',label='MELEE'},{kb='field_upgrade',label='FIELD UPGRADE'},{kb='armor',label='ARMOR PLATE (BATTLE ROYALE)'},
   {kb='menu',label='MENU'},{kb='map',label='MAP / SCORES'},{kb='backpack',label='BACKPACK / SHOP'},{kb='auto_move',label='AUTO MOVE'},
   {kb='dpad_up',label='PING'},{kb='dpad_down',label='D-PAD DOWN'},{kb='dpad_left',label='FIRE MODE'},{kb='dpad_right',label='KILLSTREAK'},
   {kb='free_mouse',label='FREE THE MOUSE (HOLD)'},
  }},
  {name='FIXES',sub='FIXES OF THE PC PORT. ON IS RECOMMENDED; TURN ONE OFF ONLY TO TEST.',rows={
   {key='vt_decode',label='BR TERRAIN TILE DECODE',opts=onoff()},
   {key='subgroup_size',label='VISIBILITY SHADER',note=R,opts={{1,'PLAIN (FIX)'},{0,'GPU WAVE OPS'}}},
   {key='load_sync',label='LOADING SYNC',note=R,opts=onoff()},
   {key='image1d_transition',label='1-D IMAGE LAYOUT FIX',note=R,opts=onoff()},
   {key='invariant_position',label='INVARIANT POSITIONS',note=R,opts=onoff()},
   {key='static_shading_rate',label='FIXED SHADING RATE',note=R,opts=onoff()},
   {key='pipeline_cache',label='PIPELINE CACHE ON DISK',note=R,opts=onoff()},
   {key='astc_gpu',label='GPU TEXTURE DECODING',note=R,opts=onoff()},
   {key='half_float_shaders',label='HALF-FLOAT SHADERS',note=R,opts=onoff()},
   {key='depth_clamp_fix',label='DEPTH CLAMP FIX',opts=onoff()},
   {key='queue_order',label='SECOND-QUEUE SYNC',note=R,opts=onoff()},
  }},
  {name='EXPERIMENTAL',sub='EARLIER TEST SWITCHES. OFF / DEFAULT IS RECOMMENDED.',rows={
   {key='shadow_compare_fix',label='SHADOW COMPARE IN SHADER',note=R,opts=onoff()},
   {key='shadow_compare_bias',label='SHADOW COMPARE BIAS',note=R,opts={{1,'1'},{16,'16'},{1000000,'ALWAYS LIT'}}},
   {key='linear_depth32',label='32-BIT LINEAR DEPTH',note=R,opts=onoff()},
   {key='depth24_emulation',label='24-BIT SHADOW DEPTH',note=R,opts=onoff()},
   {key='ftou_floor',label='FLOAT-TO-UINT FLOOR',note=R,opts=onoff()},
   {key='single_queue',label='SINGLE GPU QUEUE',note=R,opts=onoff()},
   {key='depth_bias_live',label='LIVE DEPTH BIAS',note=R,opts=onoff()},
   {key='depth_match_bias',label='DEPTH MATCH TOLERANCE',opts={{0,'OFF'},{4,'4'},{16,'16'},{64,'64'}}},
   {key='depth_bias_scale',label='DEPTH BIAS SCALE',note=R,opts={{0.5,'0.5X'},{1,'1X'},{2,'2X'},{4,'4X'}}},
   {key='depth_slope_scale',label='DEPTH SLOPE SCALE',note=R,opts={{0.5,'0.5X'},{1,'1X'},{2,'2X'},{4,'4X'}}},
   {key='depth_bias_add',label='DEPTH BIAS ADD',note=R,opts={{-8,'-8'},{0,'0'},{8,'+8'}}},
   {key='device_spec',label='MAP DETAIL (DEVICE TIER)',note=R,opts={{-1,'FULL (PHONE)'},{0,'LOW'}}},
  }},
 }
 -- Android (the Recomp Mod APK, tools/android/wzm_android.js): no PC display / mouse / key / Vulkan-fix options there;
 -- update checks and the controller choice instead.
 G.android=type(WZM_CFG)=='table' and WZM_CFG.platform=='android'
 -- [mwii] PC: MWII's sensitivity scale (runtime/shims_window.c): numbers with fine steps, or typed (num = low, high, steps,
 -- decimals). Android keeps its own scale and keys (wzm_android.js [kbm]).
 for _,t in ipairs(G.tabs) do
  if t.name=='MOUSE' and not G.android then
   for i,r in ipairs(t.rows) do if r.key=='mouse_sensitivity' then
    t.rows[i]={key='mw_sensitivity',label='MOUSE SENSITIVITY',num={0.01,100,{1,0.1,0.01},2}}
    table.insert(t.rows,i+1,{key='ads_multiplier',label='ADS SENSITIVITY MULTIPLIER',num={0.01,4,{0.5,0.1,0.01},2}})
    table.insert(t.rows,i+3,{key='mouse_dpi',label='MOUSE DPI',num={100,32000,{400,100,10},0}}) break end end
   for i,r in ipairs(t.rows) do if r.key=='mouse_sensitivity_y' then t.rows[i]={key='mouse_sensitivity_y',label='VERTICAL MULTIPLIER',num={0.25,4,{0.5,0.1,0.01},2}} end end
  elseif t.name=='KEYS' and G.android then
   for i=#t.rows,1,-1 do local k=t.rows[i].kb if k=='prone' or k=='interact' or k=='field_upgrade' or k=='armor' or k=='backpack' or k=='auto_move' then table.remove(t.rows,i) elseif k=='reload' then t.rows[i].label='RELOAD / INTERACT' elseif k and k:sub(1,5)=='dpad_' then t.rows[i].label='D-PAD '..k:sub(6):upper() end end
  end
 end
 if G.android then
  -- MOUSE / KEYS: keyboard + mouse in a match (wzm_android.js [kbm], 2026-12-13); the mouse always aims 1:1 there, the
  -- controller rows of the PC MOUSE tab are elsewhere (CONTROLLER IN GAME MENUS on DISPLAY) or PC only (Switch Pro)
  local dropTab={FIXES=true,EXPERIMENTAL=true}
  local dropRow={upscaler=true,fsr_sharpness=true,vsync=true,frame_pacing=true,overlay=true,anisotropy=true,menu_bg=true,
   mouse_aim=true,mouse_smoothing=true,switch_layout=true,pad_pointer=true}
  local tabs={}
  for _,t in ipairs(G.tabs) do
   if not dropTab[t.name] then
    local rows={} for _,r in ipairs(t.rows) do if not (r.key and dropRow[r.key]) then rows[#rows+1]=r end end
    t.rows=rows;tabs[#tabs+1]=t
   end
  end
  -- TEXTURE DOWNLOAD on Android = the map detail stream (Prefetch 'mainHub', G.lnMapDetail; also on the launcher page)
  for _,t in ipairs(tabs) do for i,r in ipairs(t.rows) do if r.key=='texture_dl' then
   t.rows[i]={key='map_detail_dl',label='MAP DETAIL DOWNLOAD',opts={{1,'ON'},{0,'OFF (LOWER DETAIL)'}}}
  end end end
  local disp=tabs[1].rows
  -- MAIN MENU STYLE (wzm_android.js sends the setting as menu_style_set; the PC menus work by touch too)
  for i,r in ipairs(disp) do if r.key=='menu_style' then
   disp[i]={key='menu_style_set',label='MAIN MENU STYLE',opts={{'pc','PC (TOUCH OR CONTROLLER)'},{'mobile','MOBILE (GAME)'}}}
  elseif r.key=='render_scale' then   -- wzm_android.js: the engine's render size (0x188a710), applied live
   disp[i]={key='render_scale',label='RENDER RESOLUTION',opts={{0,'GAME'},{100,'100%'},{90,'90%'},{80,'80%'},{70,'70%'},{60,'60%'},{50,'50%'}}}
  elseif r.key=='fps_limit' then   -- 30..120 (wzm_android.js clamps; a 60 Hz screen stops at 60)
   disp[i]={key='fps_limit',label='FRAME RATE',opts={{30,'30'},{40,'40'},{60,'60'},{90,'90'},{120,'120'}}}
  end end
  -- FRAME GENERATION (wzm_android.js [framegen], 2026-12-10): the game renders half of FRAME RATE, a made frame between
  -- every two of its frames gives the rest (60 on a 60 Hz screen from 30; 120 on a 120 Hz screen from 60). Live.
  for i,r in ipairs(disp) do if r.key=='fps_limit' then table.insert(disp,i+1,{key='frame_gen',label='FRAME GENERATION',opts={{0,'OFF'},{1,'ON (GAME AT HALF)'}}}) break end end
  -- PERFORMANCE OVERLAY (wzm_android.js [perfov] + G.ovTick, 2026-12-11): FPS only, or the PC overlay's full lines + graph
  do local ovRows={{key='overlay_mode',label='PERFORMANCE OVERLAY',opts={{0,'OFF'},{1,'FPS ONLY'},{2,'FULL'}}},
    {key='overlay_pos',label='OVERLAY POSITION',opts={{0,'TOP LEFT'},{1,'TOP RIGHT'},{2,'BOTTOM LEFT'},{3,'BOTTOM RIGHT'}}},
    {key='overlay_size',label='OVERLAY SIZE',opts={{80,'SMALL'},{100,'NORMAL'},{130,'LARGE'}}},
    {key='overlay_opacity',label='OVERLAY BACKDROP',opts={{0,'NONE'},{35,'LIGHT'},{60,'NORMAL'},{85,'DARK'}}}}
   local at=#disp for i,r in ipairs(disp) do if r.key=='frame_gen' then at=i break end end
   for k,row in ipairs(ovRows) do table.insert(disp,at+k,row) end end
  -- ARM ASR (wzm_android.js [asr], 2026-12-11): Arm Accuracy Super Resolution instead of FSR 1 (the game's SMAA T2X is
  -- turned on with it: ASR uses its motion vectors and jitter). ASR QUALITY: its shader quality mode.
  -- (WIP 2026-12-11: only offered when WZM_CFG.asr is set = files/libwzmasr.so present, see wzm_android.js [asr])
  if type(WZM_CFG)=='table' and WZM_CFG.asr then
  for _,t in ipairs(tabs) do local rows=t.rows or {} for i,r in ipairs(rows) do if r.key=='engine_upscaler' then
   r.opts[#r.opts+1]={5,'ARM ASR'}
   table.insert(rows,i+1,{key='asr_quality',label='ASR QUALITY',opts={{1,'QUALITY'},{2,'BALANCED'}}}) break end end end
  end
  disp[#disp+1]={key='pad_pointer',label='CONTROLLER IN GAME MENUS',opts={{0,'FOCUS FRAME'},{1,'GAME\'S OWN'}}}
  disp[#disp+1]={key='auto_update',label='CHECK FOR UPDATES',opts={{1,'AT START'},{0,'OFF'}}}
  disp[#disp+1]={key='android_launcher',label='LAUNCHER AT START',opts={{1,'ON'},{0,'OFF'}}}
  G.tabs=tabs
 end
 -- [fsr4] PC: ENGINE UPSCALER = FSR 4 in place of the engine's FSR 2 (which runs no upscaler in this build). Picked:
 -- the engine runs its FSR 1 path with SMAA T2X (render size from RENDER RESOLUTION, motion vectors) and the runtime puts
 -- AMD FSR 4 in place of the FSR 1 pass (FSR 3.1 on GPUs without FSR 4); [graphics] upscaler_ml = 1.
 if not G.android and G.tabs then
  for _,t in ipairs(G.tabs) do for _,r in ipairs(t.rows or {}) do if r.key=='engine_upscaler' then
   for i,o in ipairs(r.opts) do if o[1]==4 then r.opts[i]={'fsr4','FSR 4'} end end end end end
 end
 -- [pcfg] PC: FRAME GENERATION (AMD FSR frame generation with the game's motion vectors, runtime shims_vulkan.c [pcfg]):
 -- one generated frame between every two of the game's. Takes full effect after a restart (the window gets one more image).
 if not G.android and G.tabs then local done=false
  for _,t in ipairs(G.tabs) do local rows=t.rows or {} for i,r in ipairs(rows) do if not done and r.key=='vsync' then
   table.insert(rows,i+1,{key='frame_gen',label='FRAME GENERATION',note='AFTER RESTART',opts={{0,'OFF'},{1,'ON'}}}) done=true end end end
 end
 -- [bo6onoff] BO6 GUNS, only with the files (w452_zones.inc lab_w452_tag, wzm_android.js W452): from the next start, G.bo6Tick asks for it
 if G.tabs and type(WZM_CFG)=='table' and tostring(WZM_CFG.bo6_set or '')~='' then local r=G.tabs[1].rows r[#r+1]={key='bo6_guns',label='BO6 GUNS',note=R,opts=onoff()} end
 G.tab=G.tab or 1
 local function same(a,b)
  if type(a)=='number' or type(b)=='number' then return math.abs((tonumber(a) or -1)-(tonumber(b) or -2))<0.001 end
  return tostring(a)==tostring(b)
 end
 local function font() return FONTS.GetFont(FONTS.PrimaryBold.File) end
 local function rect(parent,x,y,w,h,color,alpha)
  local e=LUI.UIImage.new();e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
  e:SetRGBFromInt(color);e:SetAlpha(alpha or 1);parent:addElement(e);return e
 end
 local function text(parent,value,x,y,w,h,size,left)
  local e=LUI.UIText.new();e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
  e:SetFont(font());e:SetFontSize(size*_1080p)
  e:SetAlignment(left and LUI.Alignment.Left or LUI.Alignment.Center);e:setText(value);parent:addElement(e);return e
 end
 -- Controller navigation without a pointer (our own screens): every button / hit area registers its rectangle with
 -- the screen root it was added to; the native side sends d-pad / stick / A / B / LB / RB / Start / Y presses while
 -- pad_nav=1 (cfg.pad_nav_seq + cfg.pad_nav_ev, one letter per press), and a focus frame moves between the items.
 G.navItems=setmetatable({},{__mode='k'});G.navFocus={}
 function G.navAdd(root,id,x,y,w,h,action)
  local l=G.navItems[root]; if not l then l={};G.navItems[root]=l end
  for _,it in ipairs(l) do if it.id==id then it.x,it.y,it.w,it.h,it.action=x,y,w,h,action;return end end
  l[#l+1]={id=id,x=x,y=y,w=w,h=h,action=action}
 end

 -- [taproot] (2026-12-23) the full-screen root of our pages is a button, so that the menu below gets no touch. A tap on an empty spot goes
 -- to the root, and LUI then runs the page's FIRST button: on ONLINE that was HOST / STOP HOSTING (a stray tap closed the lobby and threw all
 -- guests out), in the list of internet games the first game, elsewhere BACK or a tab. The root takes those taps itself.
 function G.rootTap(o) for _,e in ipairs({'button_action','button_action_disable'}) do o:registerEventHandler(e,function() return true end) end end

 -- ===== touch scrolling on our pages (2026-12-05) =====================================================================
 -- Every touch reaches LUI as LUI.UIRoot.ProcessTouchEvent(root, {name=touchbegin|touchmove|touchend, id, x, y}) (PC: the
 -- runtime's touch queue, i.e. touchscreen, mouse button and pad_touch; Android: the game's own touches). While one of our
 -- pages has the controller (G.navRoot, not a game menu), a touch that moves more than TS_THR (3 % of the screen height)
 -- is a drag: the buttons get a touchend far off screen (so no tap, no equip, no page change) and the rest of that touch
 -- scrolls the list it began on (G.tsAdd: a rectangle of the page in its 1920 x 1080 layout units, the size of one row /
 -- column, and a function that scrolls the list by n rows), following the finger row by row. Shorter touches are taps
 -- and reach the buttons as before. Game menus are left alone (their lists follow a drag themselves).
 G.tsAreas=setmetatable({},{__mode='k'})
 -- [taphold] (2026-12-23) a page that is built again while a finger is on it loses that tap (the touched button is gone before the finger
 -- lifts): the DMZ backpack / chest page is rebuilt with every item found, the ONLINE and LAN pages with every change of the list. Such a
 -- rebuild waits until the finger is up, for a second at most (a touch whose button went away gets no touchend).
 G.td={}
 function G.tdHeld() local h=false for id,t in pairs(G.td) do if (G.tkN or 0)-t<5 then h=true else G.td[id]=nil end end return h end
 function G.tsAdd(root,x,y,w,h,step,horiz,fn)
  local l=G.tsAreas[root] if not l then l={};G.tsAreas[root]=l end
  l[#l+1]={x=x,y=y,w=w,h=h,step=step,horiz=horiz,fn=fn}
 end
 -- a list scroll: top moves by d (clamped to lo..hi), the focused index moves with it; returns the rows really moved
 function G.tsMove(top,idx,d,lo,hi,per,n)
  local nt=math.max(lo,math.min(hi,top+d)) local r=nt-top
  return nt,math.max(1,math.min(math.max(n,1),idx+r*(per or 1))),r
 end
 local TS_THR=32
 local function tsUnits(px,py)
  local ok,x1,y1,x2,y2=pcall(function() return LUI.primaryRoot:getRect() end)
  if not ok or not y2 or y2<=y1 then return nil end
  local sc=(y2-y1)/1080
  return (px-(x1+x2)/2)/sc,(py-(y1+y2)/2)/sc
 end
 function G.tsInstall()
  local RT=rawget(_G,'LUI') and LUI.UIRoot
  if type(RT)~='table' or rawget(RT,'_wzmTs') then return end   -- once per Lua state
  local orig=RT.ProcessTouchEvent if type(orig)~='function' then return end
  rawset(RT,'_wzmTs',true)
  local T
  RT.ProcessTouchEvent=function(root,ev,...)
   if type(ev)~='table' then return orig(root,ev,...) end
   local nm=ev.name
   if nm=='touchbegin' then G.td[ev.id or 0]=G.tkN or 0 elseif nm=='touchend' then G.td[ev.id or 0]=nil end
   if nm=='touchbegin' then
    T=nil
    local r,kind pcall(function() r,kind=G.navRoot() end)
    if r and kind and kind~='game' and kind~='aar' then
     local ux,uy=tsUnits(ev.x,ev.y)
     if ux then
      T={id=ev.id,x=ux,y=uy,applied=0}
      for _,a in ipairs(G.tsAreas[r] or {}) do if ux>=a.x and ux<=a.x+a.w and uy>=a.y and uy<=a.y+a.h then T.area=a end end
     end
    end
   elseif T and ev.id==T.id and (nm=='touchmove' or nm=='touchend') then
    local ux,uy=tsUnits(ev.x,ev.y)
    if ux and not T.drag and math.abs(ux-T.x)+math.abs(uy-T.y)>TS_THR then
     T.drag=true
     local c={} for k,v in pairs(ev) do c[k]=v end
     c.name='touchend';c.x=-100000;c.y=-100000
     pcall(orig,root,c,...)
    end
    if T.drag then
     local a=T.area
     if a and ux then
      local d=a.horiz and (T.x-ux) or (T.y-uy)
      local n=(d>=0) and math.floor(d/a.step+0.35) or -math.floor(-d/a.step+0.35)
      if n~=T.applied then local dd=n-T.applied T.applied=n local ok,err=pcall(a.fn,dd) if not ok then G.log[#G.log+1]='log:touch scroll error '..tostring(err) end end
     end
     if nm=='touchend' then T=nil end
     return true
    end
    if nm=='touchend' then T=nil end
   end
   return orig(root,ev,...)
  end
  G.log[#G.log+1]='log:touch scrolling on'
 end
 -- the screen that takes the controller now (topmost of ours), its kind and what B / LB / RB / Start / Y do there
 function G.navRoot()
  if G.overlay and G.overlayTop==G.topName then return G.overlay,'gfx' end
  if G.lanOverlay then return G.lanOverlay,'lan' end
  if G.playOverlay then return G.playOverlay,'play' end
  if G.pcRoot and G.topName=='MainMenuMobile' and G.pcFor and not G.navHubOff then return G.pcRoot,'hub' end
  return nil
 end
 local function navRing(root,it)
  local r=G.navRingFor==root and G.navRingEl
  if not r then
   r=LUI.UIElement.new();r:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
   for i=1,4 do local e=LUI.UIImage.new();e:SetRGBFromInt(15000660);r['s'..i]=e;r:addElement(e) end   -- the START MATCH yellow
   root:addElement(r);G.navRingFor=root;G.navRingEl=r
  end
  local t=4;local x,y,w,h=it.x-t,it.y-t,it.w+2*t,it.h+2*t
  local function put(e,a,b,c,d) e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,a*_1080p,b*_1080p,c*_1080p,d*_1080p) end
  put(r.s1,x,x+w,y,y+t);put(r.s2,x,x+w,y+h-t,y+h);put(r.s3,x,x+t,y,y+h);put(r.s4,x+w-t,x+w,y,y+h)
 end
 function G.navCurrent(root,kind)
  local l=G.navItems[root] or {}
  if #l==0 then return nil,l end
  local want=G.navFocus[kind]
  for _,it in ipairs(l) do if it.id==want then return it,l end end
  local def=l[1]
  if kind=='hub' then for _,it in ipairs(l) do if it.id=='WZMPcStart' then def=it end end end
  if kind=='lan' or kind=='play' or kind=='gfx' then for _,it in ipairs(l) do if it.y>-380 then def=it break end end end
  if kind=='play' then   -- start on what is selected now
   local lab=rawget(_G,'ProjectWZMLocalCustomization')
   if type(lab)=='table' then for _,it in ipairs(l) do
    if it.id=='WZMPlayMap_'..tostring(lab.selectedMap) or it.id=='WZMPlayMode_'..tostring(lab.mpMode) or it.id=='WZMPlaySquad_'..tostring(lab.squadSize) or it.id=='WZMPlaySec_'..tostring(G.section and G.section() or 'wz') then def=it end
   end end
  end
  G.navFocus[kind]=def.id;return def,l
 end
 local function navMove(cur,l,dx,dy,wide)
  local cx,cy=cur.x+cur.w/2,cur.y+cur.h/2;local best,bs
  for _,it in ipairs(l) do if it~=cur then
   local ix,iy=it.x+it.w/2,it.y+it.h/2
   local along=(ix-cx)*dx+(iy-cy)*dy
   -- overlap on the cross axis counts as "in line"
   local ov,perp
   if dx~=0 then ov=math.min(it.y+it.h,cur.y+cur.h)-math.max(it.y,cur.y);perp=math.abs(iy-cy)
   else ov=math.min(it.x+it.w,cur.x+cur.w)-math.max(it.x,cur.x);perp=math.abs(ix-cx) end
   -- up / down: nearest by distance (any column); left / right: only items in the same row band or roughly level
   local inCone=wide or dy~=0 or ov>0
   if ov>0 then perp=perp*0.1 end
   if along>8 and inCone then local sc=along+perp*3 if not bs or sc<bs then best,bs=it,sc end end
  end end
  -- nothing straight that way: up / down may still reach a row that is off to the side (e.g. the top tabs)
  if not best and dy~=0 and not wide then return navMove(cur,l,dx,dy,true) end
  return best
 end
 G.navMove=navMove
 function G.navBack(kind)
  if kind=='gfx' then pcall(G.finish) elseif kind=='lan' then pcall(G.lanBack) elseif kind=='play' then if G.playKind=='ready' and G.readyClose then G.readyClose('B pressed') else G.playClose() end
  elseif kind=='hub' and G.sc and G.scCancel then G.scCancel('B pressed') end   -- (2026-12-05) CANCEL a running start
 end
 function G.navEvent(k)
  local root,kind=G.navRoot(); if not root then return end
  local cur,l=G.navCurrent(root,kind); G.navShown=true
  if k=='B' then G.navBack(kind) return end
  if k=='S' and kind=='hub' then for _,it in ipairs(l) do if it.id=='WZMPcStart' then pcall(it.action) end end return end
  -- [side] X (controller) / T (keyboard, a pad_nav letter from shims_window.c / wzm_android.js): switch SPECGRU <-> KORTAC
  if (k=='X' or k=='T') and kind=='hub' then if G.section and G.section()=='wz' then return end if G.sideToggle then pcall(G.sideToggle) end return end
  if (k=='X' or k=='T') and kind=='play' and G.playKind=='bots' then if G.sideToggle then pcall(G.sideToggle) end G.playOpen(G.playParent,'bots') return end
  if k=='T' then return end
  if k=='Y' and kind=='hub' then for _,it in ipairs(l) do if it.id=='WZMPcGraphics' then pcall(it.action) end end return end
  if (k=='L' or k=='R') and kind=='gfx' then local n=#(G.tabs or {}) if n>0 then G.tab=((G.tab or 1)-1+(k=='R' and 1 or -1))%n+1;G.navFocus.gfx='WZMGfxTab'..G.tab;G.close();G.open(G.parent) end return end
  if (k=='L' or k=='R') and kind=='play' then for _,it in ipairs(l) do if it.id==(k=='L' and 'WZMPlayTab1' or 'WZMPlayTab2') then pcall(it.action) end end return end
  if not cur then return end
  if k=='A' then pcall(cur.action) return end
  local d={U={0,-1},D={0,1},Lf={-1,0},Rt={1,0}}
  local m=d[k=='<' and 'Lf' or k=='>' and 'Rt' or k]
  if m then local nx=navMove(cur,l,m[1],m[2]) if nx then G.navFocus[kind]=nx.id end end
 end
 -- every tick: pad_nav on while one of our screens has the controller; new presses; the frame on the focused item
 function G.navTick(cfg)
  local root,kind=G.navRoot()
  local inMatch=false;pcall(function() inMatch=CONDITIONS.InGame() and true or false end)
  local want=(root and (not inMatch or kind=='il' or kind=='aar' or kind=='game' or kind=='bag')) and 1 or 0
  -- PC in a match: the runtime keeps the controller for the game unless it is told 2 (squad-out summary: SPECTATE / MAIN MENU)
  local pn=(want==1 and inMatch and (kind=='aar' or kind=='bag' or kind=='il') and not G.android) and 2 or want
  if pn~=G.navWant then G.navWant=pn;G.pending[#G.pending+1]='set:pad_nav='..pn end
  -- PC: on every page of ours the mouse wheel sends w / W (runtime/shims_window.c) instead of a short swipe that hit our
  -- buttons like a tap (fast wheel scrolling on OPERATORS equipped operators and could close the page); w / W move the
  -- page's list like up / down (G.navEvent below). The game's own menus keep the swipe, which scrolls their lists.
  if not G.android then
   local wn=(want==1 and kind and kind~='game' and kind~='aar') and 1 or 0
   if wn~=G.wheelNav then G.wheelNav=wn;G.pending[#G.pending+1]='set:wheel_nav='..wn end
  end
  if G.android then   -- [backkey] the phone's back gesture: ours on our own pages, the game's in its menus and on the main menu
   local bn=(want==1 and kind and kind~='game' and kind~='aar' and kind~='hub') and 1 or 0
   if bn~=G.backNav then G.backNav=bn;G.pending[#G.pending+1]='set:back_nav='..bn end
  end
  local seq=type(cfg)=='table' and tonumber(cfg.pad_nav_seq)
  if seq then
   local ev=tostring(cfg.pad_nav_ev or '')
   if not G.navSeq or seq<G.navSeq then G.navSeq=seq end
   local first=seq-#ev+1
   for s=math.max(G.navSeq+1,first),seq do local c=ev:sub(s-first+1,s-first+1) if want==1 and c=='b' then G.uiBack() elseif want==1 and c~='' then pcall(G.navEvent,c) end end
   G.navSeq=seq
  end
  root,kind=G.navRoot()
  if root and G.navShown then local it=G.navCurrent(root,kind) if it then pcall(navRing,root,it) end end
 end
 -- Controller navigation in the game's own menus (no screen of ours on top, not in a match): every tick the top
 -- menu's element tree is scanned for visible elements that take button_action (the game's buttons), their screen
 -- rectangles go into G.navItems like our own buttons, so the same focus frame / movement apply. A = the element's
 -- own button_action, B = the menu's back button (or leave the menu), moving onto an item of a scrolling grid
 -- scrolls the grid to it. [input] pad_pointer=1 keeps the old controller pointer in the game's menus instead.
 G.gn={tick=0}
 local function gnAlpha(e) local ok,a=pcall(function() return e:GetAlpha() end) return (not ok) or a==nil or a>0.01 end
 local function gnRow(grid,el)
  local ok,rows,cols=pcall(function() return grid:GetNumRows(),grid:GetNumColumns() end)
  if not ok then return end
  for r=0,(rows or 0)-1 do for c=0,(cols or 1)-1 do
   local ok2,x=pcall(function() return grid:GetElementAtPosition(c,r) end)
   if ok2 and x==el then return r,c end
  end end
 end
 function G.gnScan(menu)
  local ok,mx1,my1,mx2,my2=pcall(function() return menu:getRect() end)
  local rok,_,_,RW,RH=pcall(function() return LUI.primaryRoot:getRect() end)
  if not ok or not rok or not RH or RH<=0 or not mx1 or not mx2 then return {} end
  local k=RH/1080;local cx,cy=(mx1+mx2)/2,(my1+my2)/2
  local list={};local back
  local function walk(e,d,grid)
   if d>30 or #list>300 then return end
   if e._wzmHidden or e._wzmNoInput or e.id=='WZMNavRing' then return end
   local tn0=tostring(e._typeName or '')
   if tn0:find('Notification',1,true) or tn0:find('Toast',1,true) then return end   -- chat / social toasts (invisible until shown)
   if not gnAlpha(e) then return end
   if e._isGrid then grid=e end
   local h=e.m_eventHandlers
   local tn=tostring(e._typeName or '')
   local slider=type(h)=='table' and (h.button_left~=nil or tn:find('Slider',1,true)~=nil) and not tn:find('Scrollbar',1,true)
   local tap=type(h)=='table' and h.touchend~=nil and e._focusable==true and not e._isGrid and not tn:find('Scrollbar',1,true)
   if type(h)=='table' and e._focusable~=false and not e._isGrid and (h.button_action or slider or tap) then
    local ok2,x1,y1,x2,y2=pcall(function() return e:getRect() end)
    if ok2 and x2 and x2-x1>4 and y2-y1>4 then
     local on=x2>0 and y2>0 and x1<RW and y1<RH
     if on and grid then   -- inside a scrolling grid: fully inside the grid's visible area
      local gok,gx1,gy1,gx2,gy2=pcall(function() return grid:getRect() end)
      if gok and gy2 then on=x1>=gx1-2 and y1>=gy1-2 and x2<=gx2+2 and y2<=gy2+2 end
     end
     if on or grid then
      local el=e;local kind=h.button_action and 'button' or slider and 'slider' or 'tap'
      -- option rows: the press belongs to the switch / dropdown / toggle inside the row, not the row itself
      if kind=='button' then
       local function inner(x,dd) if dd>6 then return end local c=x:getFirstChild() while c do
         local ch=c.m_eventHandlers local tn2=tostring(c._typeName or '')
         if type(ch)=='table' and ch.button_action and c._focusable~=false and (tn2:find('Switch',1,true) or tn2:find('Dropdown',1,true) or tn2:find('Toggle',1,true) or tn2:find('Check',1,true) or tn2:find('Selector',1,true)) then return c end
         local r=inner(c,dd+1) if r then return r end c=c:getNextSibling() end end
       el=inner(e,0) or e
      end
      local px={x1/RW,y1/RH,x2/RW,y2/RH}
      list[#list+1]={id=tostring(e),el=e,grid=grid,on=on,kind=kind,px=px,x=(x1-cx)/k,y=(y1-cy)/k,w=(x2-x1)/k,h=(y2-y1)/k,
       action=function()
        if kind=='button' then el:processEvent({name='button_action',controller=0,target=el})
        else G.pending[#G.pending+1]=string.format('set:pad_touch=tap,%.4f,%.4f',(px[1]+px[3])/2,(px[2]+px[4])/2) end
       end}
      if on and (e.id=='BackButton' or e.id=='MobileBackButton') then back=e end
     end
    end
    return   -- a button's children are its own parts
   end
   local c=e:getFirstChild() while c do walk(c,d+1,grid) c=c:getNextSibling() end
  end
  walk(menu,0,nil)
  local rank={button=1,slider=2,tap=3};local uniq={}
  for _,it in ipairs(list) do
   local dup
   for j,u in ipairs(uniq) do if math.abs(u.x-it.x)<6 and math.abs(u.y-it.y)<6 and math.abs(u.w-it.w)<math.max(12,u.w*0.1) and math.abs(u.h-it.h)<math.max(12,u.h*0.1) then dup=j break end end
   if not dup then uniq[#uniq+1]=it elseif rank[it.kind]<rank[uniq[dup].kind] then uniq[dup]=it end
  end
  -- an item lying inside a bigger one (an expand arrow on an option row) is not a stop of its own
  list={}
  for _,it in ipairs(uniq) do
   local inside=false
   for _,u in ipairs(uniq) do if u~=it and u.w*u.h>it.w*it.h*2 and it.x>=u.x-2 and it.y>=u.y-2 and it.x+it.w<=u.x+u.w+2 and it.y+it.h<=u.y+u.h+2 then inside=true break end end
   if not inside then list[#list+1]=it end
  end
  table.sort(list,function(a,b) if math.abs(a.y-b.y)>8 then return a.y<b.y end return a.x<b.x end)
  -- an open dropdown is modal: only its option buttons
  local opts={}
  for _,it in ipairs(list) do if tostring(it.el._typeName or ''):find('DropdownList',1,true) then opts[#opts+1]=it end end
  G.gn.modal=#opts>0
  if #opts>0 then list=opts end
  G.gn.back=back
  return list
 end
 -- Android with a controller in use: the end-of-match summary (ScoreboardLayer/MobileBRAARSummary) is no FlowManager
 -- menu and shows while the game still reports a match (often with MainMenuMobile already loaded under it), so neither
 -- the game nor our navigation took the pad there and RETURN TO MENU could only be touched (Retroid, 2026-12-03).
 -- Its button_action does nothing (touch only, like the sliders), so A / Start tap the button's centre.
 -- G.gnTestPad=true stands in for a connected pad in tests (adb taps count as touch and switch the pad state off).
 function G.gnPad() return G.android and (G.gnTestPad==true or (type(G.cfg)=='table' and tonumber(G.cfg.pad_connected)==1)) end
 local function gnKid(e,id)
  if not e then return nil end
  local ok,c=pcall(function() return e:getFirstChild() end)
  while ok and c do if c.id==id then return c end c=c:getNextSibling() end
 end
 local function gnShown(e)
  while e do if not gnAlpha(e) then return false end local ok,p=pcall(function() return e:getParent() end) e=ok and p or nil end
  return true
 end
 function G.gnAar()
  if not G.gnPad() then return nil end
  local over=false
  pcall(function() over=DataSources.inGame.MP.match.matchOver:GetValue(0)==true end)
  if not over then return nil end   -- never while a match is played
  local s=gnKid(gnKid(LUI.primaryRoot,'ScoreboardLayer'),'MobileBRAARSummary')
  local b=gnKid(gnKid(gnKid(s,'MobileBRAARSummaryButtons'),'MobileMPMenuButton'),'PlayAgainButton')
  if not b or not gnShown(b) then return nil end
  local ok,x1,y1,x2,y2=pcall(function() return b:getRect() end)
  local rok,_,_,RW,RH=pcall(function() return LUI.primaryRoot:getRect() end)
  if not ok or not rok or not x2 or not RH or RH<=0 or x2-x1<4 then return nil end
  local k=RH/1080
  G.navItems[s]={{id='WZMAarReturn',x=(x1-RW/2)/k,y=(y1-RH/2)/k,w=(x2-x1)/k,h=(y2-y1)/k,action=function()
   G.pending[#G.pending+1]=string.format('set:pad_touch=tap,%.4f,%.4f',(x1+x2)/2/RW,(y1+y2)/2/RH)
   G.log[#G.log+1]='log:match summary: return to menu (controller)'
  end}}
  G.navFocus.aar='WZMAarReturn';G.navShown=true
  return s
 end
 -- (2026-12-16) Battle Royale, the own squad is out: the summary in SquadEliminatedLayer (SPECTATE / MAIN MENU) comes up
 -- while the match goes on for the others. It is a layer, no FlowManager menu: the mouse stayed captured (PC) and no
 -- controller reached it. Returns the summary and its shown buttons; tapped like the one above.
 function G.seSummary()
  local s=gnKid(gnKid(LUI.primaryRoot,'SquadEliminatedLayer'),'MobileBRAARSummary')
  local bs=gnKid(s,'MobileBRAARSummaryButtons')
  if not bs or not gnShown(bs) then G.seUp=nil return nil end
  local rok,_,_,RW,RH=pcall(function() return LUI.primaryRoot:getRect() end)
  if not rok or not RH or RH<=0 then return nil end
  local k,l=RH/1080,{}
  -- the widget also holds a CONTINUE and a RETURN TO MENU button that are never drawn here, and SPECTATE is no longer
  -- drawn once the match is over; their alpha reads 1 all the same, so the two real ones are named
  local over=false pcall(function() over=DataSources.inGame.MP.match.matchOver:GetValue(0)==true end)
  if not over then pcall(function() over=(tonumber(DataSources.inGame.MP.match.postGameState:GetValue(0)) or 0)>0 end) end   -- earlier than matchOver
  for _,d in ipairs(over and {{'QuitButton'}} or {{'SpectateButton'},{'QuitButton'}}) do
   local b=gnKid(bs,d[1])
   if b and gnShown(b) then
    local ok,x1,y1,x2,y2=pcall(function() return b:getRect() end)
    if ok and x2 and x2-x1>=4 and y2-y1>=4 then
     l[#l+1]={id='WZMSe'..d[1],x=(x1-RW/2)/k,y=(y1-RH/2)/k,w=(x2-x1)/k,h=(y2-y1)/k,action=function()
      G.pending[#G.pending+1]=string.format('set:pad_touch=tap,%.4f,%.4f',(x1+x2)/2/RW,(y1+y2)/2/RH)
      G.log[#G.log+1]='log:squad out: '..d[1]..' (controller)'
     end}
    end
   end
  end
  if #l==0 then return nil end
  if not G.seUp then G.seUp=true;G.navFocus.aar=nil;G.log[#G.log+1]='log:squad out: summary shown, '..#l..' button(s), first '..l[1].id end
  return s,l
 end
 -- (2026-12-10) no match summary (user: "remove the summary screen after a match on both platforms"): once the match is
 -- over (inGame.MP.match.matchOver) and the summary's RETURN TO MENU (ScoreboardLayer/MobileBRAARSummary/.../
 -- PlayAgainButton) is shown, it is pressed by itself after 2 s (the combat record has its final totals by then; the
 -- button takes touch only, so a tap at its centre: pad_touch, PC runtime touch queue / Android game touch). Retried
 -- every 3 s while it stays up, at most 4 times per match. Same on PC and Android, with or without a controller.
 -- G.aarSkipOff=true turns it off.
 function G.aarSkipTick()
  local st=G.aarSkip or {} G.aarSkip=st
  local over=false
  pcall(function() local d=DataSources.inGame d=d and d.MP d=d and d.match d=d and d.matchOver over=d~=nil and d:GetValue(0)==true end)   -- not there while the menu loads and when a match goes away (it was caught, but filled the log)
  if not over or G.aarSkipOff then st.seen=nil;st.n=0;return end
  -- [lobbykeep] a guest in an online lobby waits on the summary for the host (G.lobbyGuestWaits): pressing RETURN TO MENU
  -- would take it out of the lobby
  if G.lobbyGuestWaits and G.lobbyGuestWaits() then if not st.guest then st.guest=true G.log[#G.log+1]='log:match summary: guest in a lobby, waiting for the host (not skipped)' end return end
  local b=gnKid(gnKid(gnKid(gnKid(gnKid(LUI.primaryRoot,'ScoreboardLayer'),'MobileBRAARSummary'),'MobileBRAARSummaryButtons'),'MobileMPMenuButton'),'PlayAgainButton')
  if not b or not gnShown(b) then st.seen=nil;return end
  local now=os.time()
  pcall(function() now=Engine.GetMilliseconds()/1000 end)
  if not st.seen then st.seen=now;st.next=now+2;G.log[#G.log+1]='log:match summary shown: returning to the menu in 2 s' return end
  if now<st.next or (st.n or 0)>=4 then return end
  local ok,x1,y1,x2,y2=pcall(function() return b:getRect() end)
  local rok,_,_,RW,RH=pcall(function() return LUI.primaryRoot:getRect() end)
  if not ok or not rok or not x2 or not RW or RW<=0 or not RH or RH<=0 or x2-x1<4 then return end
  st.n=(st.n or 0)+1;st.next=now+3
  G.pending[#G.pending+1]=string.format('set:pad_touch=tap,%.4f,%.4f',(x1+x2)/2/RW,(y1+y2)/2/RH)
  G.log[#G.log+1]='log:match summary skipped: return to menu (try '..st.n..')'
 end
 local navRootOurs=G.gnOursRoot or G.navRoot;G.gnOursRoot=navRootOurs
 function G.navRoot()
  local aar=G.gnAar() if aar then return aar,'aar' end
  if not G.android or G.gnPad() then
   local se,l=G.seSummary()
   if se then
    G.navItems[se]=l
    local have=false for _,it in ipairs(l) do if it.id==G.navFocus.aar then have=true end end
    if not have then G.navFocus.aar=l[1].id end
    if G.android then G.navShown=true end
    return se,'aar'
   end
  end
  local r,kind=navRootOurs()
  if r then return r,kind end
  if type(G.cfg)=='table' and tonumber(G.cfg.pad_pointer)==1 then return nil end
  local inMatch=false;pcall(function() inMatch=CONDITIONS.InGame() and true or false end)
  -- in a match only Android takes the pad into the game's menus (pause, leave popup, settings); the PC keeps its
  -- View-hold pointer there. The bare HUD (no menu) and the in-match loadouts (ours, 'il') stay as they were.
  if inMatch and not G.gnPad() then return nil end
  local top=topMenu and topMenu() or LUI.FlowManager.GetStackTop(LUI.FlowManager.GetFlowManager(LUI.primaryRoot))
  local menu=top and top.menu
  if not menu then return nil end
  if inMatch and (top.name=='MainMenuMobile' or top.name=='MobileIngameLoadoutSelection') then return nil end
  -- Android without a controller: nothing to navigate. The scan reads every element of the game's top menu; on a menu
  -- that is being torn down (in-match loadouts -> spawn) that read faulted natively and LuaJIT crashed a second later
  -- (S25, 2026-12-02). So: no scan without a pad, and a menu only once it has been on top for 3 ticks (~0.6 s).
  if G.android and not G.gnPad() then return nil end
  if G.gn.seenMenu~=menu then G.gn.seenMenu=menu;G.gn.seenAt=G.gn.tick end
  if G.gn.tick-(G.gn.seenAt or 0)<3 then return nil end
  if G.gn.menu~=menu or G.gn.force or G.gn.scanAt~=G.gn.tick then
   local fresh=G.gn.menu~=menu
   G.gn.menu=menu;G.gn.force=false;G.gn.scanAt=G.gn.tick
   local wasModal=G.gn.modal
   local l=G.gnScan(menu);G.navItems[menu]=l
   if G.gn.modal and not wasModal and #l>0 then G.gn.ddOwner=G.gn.lastItem;G.navFocus.game=l[1].id;G.gn.pressed=true end
   if wasModal and not G.gn.modal and G.gn.ddOwner then G.navFocus.game=G.gn.ddOwner.id;G.gn.ddOwner=nil end
   if fresh then G.gn.pressed=false;G.navShown=false end
   local have=false for _,it in ipairs(l) do if it.id==G.navFocus.game then have=true break end end
   if not G.gn.pressed or not have then   -- new menu / the focused item went away: the first big item on screen (not a corner icon)
    local big=0 for _,it in ipairs(l) do big=math.max(big,it.w*it.h) end
    G.navFocus.game=nil
    for _,it in ipairs(l) do if it.on and it.w*it.h>=big*0.25 and (#l==1 or it.el.id~='CloseButton') then G.navFocus.game=it.id break end end   -- a popup's X is no default
    if G.lpBtn and G.lpFor==menu then for _,it in ipairs(l) do if it.el==G.lpBtn then G.navFocus.game=it.id G.navShown=true end end end   -- [leavepad]
   end
  end
  return menu,'game'
 end
 local navEventOurs=G.gnOursEvent or G.navEvent;G.gnOursEvent=navEventOurs
 function G.navEvent(k)
  local root,kind=G.navRoot()
  if kind=='aar' then   -- the summary: A / Start = RETURN TO MENU, nothing else to move to (squad out: two buttons)
   if k~='S' and #(G.navItems[root] or {})>1 then return navEventOurs(k) end
   if k=='A' or k=='S' then local it=G.navCurrent(root,'aar') if it then pcall(it.action) end end
   return
  end
  if kind~='game' then return navEventOurs(k) end
  G.gn.pressed=true
  if k=='B' and G.gn.modal then   -- close the open dropdown through its row
   if G.gn.ddOwner then pcall(G.gn.ddOwner.action) end
   G.gn.force=true;return
  end
  if k=='B' then
   if G.gn.back then pcall(function() G.gn.back:processEvent({name='button_action',controller=0,target=G.gn.back}) end) end
   G.gn.backFor=root;G.gn.backAt=G.gn.tick;G.gn.force=true;return
  end
  -- LB / RB: the menu's tab row (elements whose type names a tab), one to the left / right of the last one used
  if k=='L' or k=='R' then
   local tabs={}
   for _,it in ipairs(G.navItems[root] or {}) do if tostring(it.el._typeName or ''):find('Tab',1,true) then tabs[#tabs+1]=it end end
   if #tabs>1 then
    table.sort(tabs,function(a,b) return a.x<b.x end)
    local i=(G.gn.tabFor==root and G.gn.tabIdx) or 1
    i=math.max(1,math.min(#tabs,i+(k=='R' and 1 or -1)))
    G.gn.tabFor=root;G.gn.tabIdx=i;pcall(tabs[i].action);G.gn.force=true
   end
   return
  end
  local cur0=G.navCurrent(root,'game')
  if cur0 and not G.gn.modal then G.gn.lastItem=cur0 end
  if (k=='<' or k=='>') and cur0 and cur0.kind=='slider' then G.gnSlide(cur0,k=='>' and 1 or -1) return end
  local before=G.navFocus.game
  navEventOurs(k)
  G.gn.force=true
  local cur=G.navCurrent(root,'game')
  if cur and cur.id~=before then G.gnShow(cur) end
 end
 -- a slider (touch only in the mobile UI): drag its handle by 5 % of the bar, or tap the bar if no handle is found
 function G.gnSlide(it,dir)
  local function find(e,pat,d) if not e or d>8 then return end if tostring(e._typeName or ''):find(pat,1,true) then return e end
   local c=e:getFirstChild() while c do local r=find(c,pat,d+1) if r then return r end c=c:getNextSibling() end end
  local bar=find(it.el,'SliderBar',0) or it.el
  local hd=find(bar,'SliderHandle',0)
  local ok,_,_,RW,RH=pcall(function() return LUI.primaryRoot:getRect() end)
  local bok,bx1,by1,bx2,by2=pcall(function() return bar:getRect() end)
  if not ok or not bok then return end
  local step=(bx2-bx1)*0.05*dir;local y=(by1+by2)/2
  local hx=(bx1+bx2)/2
  if hd then local hok,a,_,c=pcall(function() return hd:getRect() end) if hok then hx=(a+c)/2 end end
  local tx=math.max(bx1+1,math.min(bx2-1,hx+step))
  G.pending[#G.pending+1]=string.format('set:pad_touch=drag,%.4f,%.4f,%.4f,%.4f',hx/RW,y/RH,tx/RW,y/RH)
 end
 -- bring the focused item on screen (its grid scrolls to its row / column) and give it the game's own focus look
 function G.gnShow(it)
  local old=G.gn.focusEl
  if old and old~=it.el then pcall(function() old:processEvent({name='lose_focus',controller=0}) end) end
  G.gn.focusEl=it.el
  pcall(function() it.el:processEvent({name='gain_focus',controller=0}) end)
  if it.grid and not it.on then
   local r,c=gnRow(it.grid,it.el)
   if r then pcall(function() if (it.grid:GetNumColumns() or 1)>1 and it.grid:GetNumRows()==1 then it.grid:SetTargetColumn(c,true,true) else it.grid:SetTargetRow(r,true,true) end end) end
  end
 end
 local navTickOurs=G.gnOursTick or G.navTick;G.gnOursTick=navTickOurs
 function G.navTick(cfg)
  G.gn.tick=G.gn.tick+1
  -- B on a game menu whose back button did nothing (or has none): leave it like the Android Back key would
  if G.gn.backFor and G.gn.tick-G.gn.backAt>=3 then
   local m=G.gn.backFor;G.gn.backFor=nil
   local top=LUI.FlowManager.GetStackTop(LUI.FlowManager.GetFlowManager(LUI.primaryRoot))
   if top and top.menu==m and top.name~='MainMenuMobile' then pcall(function() LUI.FlowManager.RequestLeaveMenu(m) end) end
  end
  return navTickOurs(cfg)
 end
 local function button(parent,id,value,x,y,w,h,selected,action,size)
  local e=LUI.UIButton.new();e.id=id;e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
  -- the PC pages' black / yellow style: chosen = yellow with dark text, else dark grey with white text
  local fill=LUI.UIImage.new();fill:SetAnchorsAndPosition(0,0,0,0,0,0,0,0);fill:SetRGBFromInt(selected and 15000660 or 1579290);e:addElement(fill)
  local t=LUI.UIText.new();t:SetAnchorsAndPosition(0,0,0.5,0.5,0,0,-(size/2)*_1080p,(size/2)*_1080p)
  t:SetFont(font());t:SetFontSize(size*_1080p);t:SetAlignment(LUI.Alignment.Center);t:setText(value);if selected then t:SetRGBFromInt(723466) end;e:addElement(t)
  e:registerEventHandler('button_action',function()action();return true end)
  e:registerEventHandler('button_action_disable',function()action();return true end)
  parent:addElement(e);G.navAdd(parent,id,x,y,w,h,action);return e
 end
 -- BACK on every page of ours (touch / mouse): does what B does on that page
 function G.uiBack() local s=G.navShown pcall(G.navEvent,'B') G.navShown=s end
 local function backButton(o,x,y,w,h)
  button(o,'WZMBack','BACK',x or -930,y or 470,w or 240,h or 60,false,G.uiBack,28)
 end
 local function topMenu()
  local flow=LUI.FlowManager.GetFlowManager(LUI.primaryRoot)
  local top=flow and LUI.FlowManager.GetStackTop(flow)
  return top
 end
 function G.close()
  local o=G.overlay;G.overlay=nil
  if o then pcall(function()o:RemoveFromParent()end)end
 end
 -- The game's Graphics page is skipped: opening it shows ADVANCED GRAPHICS straight away (its GAME tab has the game's own
 -- options), and leaving ADVANCED GRAPHICS also leaves the game's page underneath ([game] skip_game_graphics, default 1).
 local function leaveMenu(menu)
  local fm=LUI.FlowManager
  if fm and fm.RequestLeaveMenu and pcall(fm.RequestLeaveMenu,menu) then return true end
  return pcall(function() menu:processEvent({name='button_secondary',controller=0}) end)
 end
 function G.cmd(key,value) G.pending[#G.pending+1]='set:'..key..'='..tostring(value) end
 -- The game's field of view (option FOVMobile = profile value TargetHorizontalFoV, 60..120, game default 80). Its
 -- setter is a UI wrapper; the real one (first upvalue) takes (option, controller, value).
 function G.fovGet()
  local O=OPTIONS_DATA_GENERATED and OPTIONS_DATA_GENERATED.options.FOVMobile; if not O then return nil end
  return OPTIONS.GetOptionDvarOrProfileDataGetter(O)(0)
 end
 function G.fovSet(v)
  local O=OPTIONS_DATA_GENERATED and OPTIONS_DATA_GENERATED.options.FOVMobile; if not O then return false end
  local _,raw=debug.getupvalue(OPTIONS.GetOptionDvarOrProfileDataSetter(O),1)
  raw(O,0,v); return true
 end
 -- Mouse aim (runtime/shims_window.c, [input] mouse_aim=direct) steers the right stick; while it does, the game's
 -- controller look sensitivity is raised (value v; the game caps it at 4) so fast mouse turns are not capped, and put back after.
 function G.lookSens(v)
  local ids={'LookHorzSens','LookVertSens'}
  local function opt(id) return OPTIONS_DATA_GENERATED and OPTIONS_DATA_GENERATED.options[id] end
  if v and v>0 then
   if not G.lookSaved then G.lookSaved={} for _,id in ipairs(ids) do local O=opt(id) if O then G.lookSaved[id]=OPTIONS.GetOptionDvarOrProfileDataGetter(O)(0) end end end
   for _,id in ipairs(ids) do local O=opt(id) if O then local _,raw=debug.getupvalue(OPTIONS.GetOptionDvarOrProfileDataSetter(O),1) raw(O,0,v) end end
  elseif G.lookSaved then
   for id,old in pairs(G.lookSaved) do local O=opt(id) if O then local _,raw=debug.getupvalue(OPTIONS.GetOptionDvarOrProfileDataSetter(O),1) raw(O,0,old) end end
   G.lookSaved=nil
  end
 end
 function G.finish()
  local auto=G.auto;local parent=G.parent
  G.auto=false;G.close()
  if auto and parent then
   local ok=leaveMenu(parent)
   G.log[#G.log+1]='log:advanced graphics closed: game graphics page '..(ok and 'left' or 'could not be left')
  end
 end
 function G.set(key,value)
  if key=='engine_upscaler' and not G.android then   -- [fsr4]
   local ml=(value=='fsr4') and 1 or 0
   G.cfg.upscaler_ml=ml;G.pending[#G.pending+1]='set:upscaler_ml='..ml
   if ml==1 then
    for _,kv in ipairs({{'engine_upscaler',3},{'aa_mode',2}}) do
     G.cfg[kv[1]]=kv[2];G.pending[#G.pending+1]='set:'..kv[1]..'='..kv[2]
     for _,g in ipairs(G.GAME or {}) do if g.key==kv[1] and g.dvar and G.dset then pcall(G.dset,g.dvar,kv[2]); g.last=G.dget(g.dvar) end end
    end
    G.cfg.engine_upscaler='fsr4';G.close();G.open(G.parent);return
   end
  end
  G.cfg[key]=value
  if key=='bo6_guns' and tonumber(value)==1 then G.bo6Retry() end
  G.pending[#G.pending+1]='set:'..key..'='..tostring(value)
  if key=='game_fov' and tonumber(value) and tonumber(value)>=60 then pcall(G.fovSet,tonumber(value)) end
  -- the game's own options: change the engine value now as well
  for _,g in ipairs(G.GAME or {}) do
   if g.key==key and g.dvar and G.dset and tonumber(value) and tonumber(value)>=0 then
    if key=='game_visual_quality' and G.vqMin then pcall(G.dset,G.vqMin,0) end
    pcall(G.dset,g.dvar,tonumber(value)); g.last=G.dget(g.dvar)
   end
  end
  G.close();G.open(G.parent)
 end
 do
 -- [gfxui] (2026-12-13) PC SETTINGS / SETTINGS in the launcher's style: a top bar with the tabs, one scrolling column of
 -- rows grouped under yellow section headings, each row a label with a short grey description and on the right a value
 -- field "<  VALUE  >" (left / right or a click steps through the choices) or an ON / OFF switch. Controller: up / down
 -- go row by row (the list scrolls), left / right change the value, LB / RB the tab, A the next value; the mouse wheel and
 -- a touch drag scroll the list. Data: G.tabs rows (key / label / opts / note / kb), headings from G.HEADS.
 local YEL,BLACK,PANEL,ROW,FIELD,GREY,WHITE,DARKT,SW_OFF,BTN=15000660,723466,1579290,2302758,657931,10526880,15461355,1710618,4144959,2894892
 local function font() return FONTS.GetFont(FONTS.PrimaryBold.File) end
 local function rect(p,x,y,w,h,c,a) local e=LUI.UIImage.new();e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p);e:SetRGBFromInt(c);e:SetAlpha(a or 1);p:addElement(e);return e end
 local function text(p,v,x,y,w,h,size,align,col)
  local e=LUI.UIText.new();e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
  e:SetFont(font());e:SetFontSize(size*_1080p)
  e:SetAlignment(align=='c' and LUI.Alignment.Center or align=='r' and LUI.Alignment.Right or LUI.Alignment.Left)
  e:setText(v);if col then e:SetRGBFromInt(col) end;p:addElement(e);return e
 end
 -- a touch / click area (a nav item of its own only with nav=true)
 local function area(p,id,x,y,w,h,action,nav)
  local e=LUI.UIButton.new();e.id=id;e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
  local f=LUI.UIImage.new();f:SetAnchorsAndPosition(0,0,0,0,0,0,0,0);f:SetRGBFromInt(0);f:SetAlpha(0.01);e:addElement(f)
  e:registerEventHandler('button_action',function()action();return true end)
  e:registerEventHandler('button_action_disable',function()action();return true end)
  p:addElement(e);if nav then G.navAdd(p,id,x,y,w,h,action) end;return e
 end
 local function same(a,b)
  if type(a)=='number' or type(b)=='number' then return math.abs((tonumber(a) or -1)-(tonumber(b) or -2))<0.001 end
  return tostring(a)==tostring(b)
 end
 -- short descriptions (the launcher's wording where it has the same setting)
 G.DESC={
  render_scale='The game renders at this share of the window, then scales up',
  upscaler='How the picture is scaled to the window',
  fsr_sharpness='Sharpening of the FSR 1 window scaling',
  fps_limit='Frames per second at most',
  vsync='Waits for the screen: no tearing, a little more input delay',
  frame_gen='A made frame between every two of the game\'s: smoother motion',
  frame_pacing='Who spaces the frames out while a limit is set',
  overlay='FPS, frame time, GPU and CPU over the game (Shift+F12)',
  menu_style='PC: our menus for mouse and controller. MOBILE: the game\'s own',
  menu_bg='Behind the main menu: the 3D scene or a picture',
  hud_style='The HUD in matches',
  bo6_guns='OFF: play with everyone who does not have the BO6 guns, and on Verdansk',
  game_fov='60-120; the game\'s default is 80',
  engine_upscaler='The game\'s own upscaler / sharpener',
  upscale_quality='Render size the engine upscaler starts from',
  aa_mode='Smoothing of edges',
  smaa_quality='Quality of the SMAA edge search',
  colorblind='Colour filter for colour-blind players',
  game_visual_quality='The game\'s own preset for the detail settings below',
  texture_quality='Resolution of the textures the game loads',
  texture_dl='High-detail textures and models: all in advance, or each one when you first see it',
  map_detail_dl='High-detail map data, downloaded in the background',
  shader_quality='Shader detail level of the game',
  lighting='Level of detail and lighting distance',
  shadow_cascades='How many shadow ranges are drawn',
  texture_filter='Sharpness of textures seen at an angle',
  anisotropy='Forces anisotropic filtering in the driver',
  game_shadow_quality='Shadow map resolution',
  shadows_off='Off: no shadows at all, the sun lights everything. Faster on weak devices',
  gun_shader='Draws your gun with less work, same picture. Can be faster on weak devices',
  ao_mode='Contact shadows in corners and under objects',
  ao_quality='Quality of the ambient occlusion',
  reflections='Reflections on water',
  keyboard_mouse='Off: only controllers in matches',
  mouse_aim='1:1 turns the view like a PC shooter; stick emulation is the old way',
  mouse_sensitivity='1:1: 1.0 = 0.1 degrees per mouse count',
  ads_multiplier='While aiming, on top of the zoom (1.00 = Modern Warfare II)',
  mouse_dpi='Only for the cm above: set your mouse\'s real DPI',
  mouse_sensitivity_y='Relative to the horizontal one',
  mouse_smoothing='Stick emulation only',
  invert_y='Mouse up looks down',
  aim_toggle='Hold the aim key, or press once to aim and again to stop',
  kbm_prompts='The HUD shows your keys while you play on keyboard + mouse',
  switch_layout='Nintendo Switch Pro controller button names',
  pad_pointer='The game\'s own menus: a focus frame or the game\'s pointer',
  overlay_mode='FPS only, or the full lines with a frame-time graph',
  overlay_pos='Corner of the screen',overlay_size='Size of the overlay text',overlay_opacity='Darkness of the box behind it',
  auto_update='Looks for a new Recomp Mod build when the game starts',
  android_launcher='The start page with patch notes, content and PLAY',
  menu_style_set='PC: our menus for touch and controller. MOBILE: the game\'s own',
 }
 -- section headings: tab -> {first row of the section (key, or kb:<action>), heading[, note]}
 G.HEADS={
  DISPLAY={{'render_scale','RESOLUTION'},{'fps_limit','FRAME RATE'},{'game_fov','VIEW'},{'menu_style','MENUS AND HUD'},{'menu_style_set','MENUS AND HUD'},{'pad_pointer','CONTROLLER'},{'auto_update','RECOMP MOD'}},
  GRAPHICS={{'engine_upscaler','UPSCALING'},{'aa_mode','IMAGE'},{'game_visual_quality','DETAIL'},{'shadow_cascades','SHADOWS AND LIGHT'}},
  CONTROLS={{'keyboard_mouse','KEYBOARD AND MOUSE'},{'switch_layout','CONTROLLER'},{'kb:move_forward','KEYS','SET REPLACES, ADD ADDS ONE (UP TO 4), RESET RESTORES THE DEFAULT, ESC CANCELS'}},
  ADVANCED={{'vt_decode','PC PORT FIXES','ON IS RECOMMENDED; TURN ONE OFF ONLY TO TEST'},{'shadow_compare_fix','EXPERIMENTAL','EARLIER TEST SWITCHES; OFF / DEFAULT IS RECOMMENDED'}},
 }
 -- the old seven tabs -> four (DISPLAY, GRAPHICS, CONTROLS, ADVANCED); rows keep their order
 function G.gfxRegroup()
  if G.gfxGrouped then return end
  local by={} for _,t in ipairs(G.tabs) do by[t.name]=t end
  if not (by.IMAGE or by.MOUSE or by.FIXES) then G.gfxGrouped=true return end
  local function rows(...) local out={} for _,n in ipairs({...}) do for _,r in ipairs((by[n] or {}).rows or {}) do out[#out+1]=r end end return out end
  local disp=rows('DISPLAY')
  local function take(l,k) for i,r in ipairs(l) do if r.key==k then table.remove(l,i) return r end end end
  local ups,shp=take(disp,'upscaler'),take(disp,'fsr_sharpness')   -- the window scaling rows go under RESOLUTION
  for i,r in ipairs(disp) do if r.key=='render_scale' then if shp then table.insert(disp,i+1,shp) end if ups then table.insert(disp,i+1,ups) end break end end
  do local fov=take(disp,'game_fov')   -- FIELD OF VIEW under its own heading, before the menus
   if fov then local at=#disp+1 for i,r in ipairs(disp) do if r.key=='menu_style' or r.key=='menu_style_set' then at=i break end end table.insert(disp,at,fov) end end
  local nt={}
  if by.DISPLAY then nt[#nt+1]={name='DISPLAY',rows=disp} end
  if by.IMAGE or by.DETAIL then nt[#nt+1]={name='GRAPHICS',rows=rows('IMAGE','DETAIL')} end
  if by.MOUSE or by.KEYS then nt[#nt+1]={name='CONTROLS',rows=rows('MOUSE','KEYS'),hasKb=by.KEYS~=nil} end
  if by.FIXES or by.EXPERIMENTAL then nt[#nt+1]={name='ADVANCED',rows=rows('FIXES','EXPERIMENTAL')} end
  G.tabs=nt;G.tab=math.max(1,math.min(G.tab or 1,#nt));G.gfxGrouped=true
 end
 -- the flat list of one tab: headings and rows
 local function lines(tab)
  local H={} for _,h in ipairs(G.HEADS[tab.name] or {}) do H[h[1]]=h end
  local out={} local seen={}
  for _,r in ipairs(tab.rows or {}) do
   local h=H[r.key or ('kb:'..tostring(r.kb))]
   if h and not seen[h[2]] then seen[h[2]]=true;out[#out+1]={head=h[2],note=h[3]} end
   out[#out+1]=r
  end
  return out
 end
 local function isSwitch(r) local o=r.opts return o and #o==2 and ((o[1][2]=='ON' and o[2][2]=='OFF') or (o[1][2]=='OFF' and o[2][2]=='ON')) end
 -- [bo6safe] BO6 GUNS after two failed starts: the setting is still ON, the row says OFF and why (G.bo6Held)
 local function rowValue(r) if r.key=='bo6_guns' and G.bo6Held() then return 0 end return G.cfg[r.key] end
 local function optIndex(r) for i,o in ipairs(r.opts or {}) do if same(rowValue(r),o[1]) then return i end end return nil end
 -- [mwii] number rows
 local function numText(r,v) return string.format('%.'..r.num[4]..'f',tonumber(v) or 0) end
 local function numAdd(r,d)
  local m=10^r.num[4] local v=(tonumber(G.cfg[r.key]) or r.num[1])+d
  v=math.max(r.num[1],math.min(r.num[2],math.floor(v*m+0.5)/m))
  G.set(r.key,numText(r,v))
 end
 local function numDesc(r)
  if r.key=='mw_sensitivity' then
   local s,dpi=tonumber(G.cfg.mw_sensitivity) or 5,tonumber(G.cfg.mouse_dpi) or 800
   return string.format('As in Modern Warfare II: %.1f cm for a full turn at %d DPI',360/(0.0066*math.max(s,0.01))/math.max(dpi,1)*2.54,dpi)
  end
  return G.DESC[r.key]
 end
 function G.gfxStep(r,d)
  if r.num then return numAdd(r,d*r.num[3][2]) end
  local n=#(r.opts or {}) if n==0 then return end
  local i=optIndex(r) or (d>0 and 0 or n+1)
  i=((i-1+d)%n)+1
  G.set(r.key,r.opts[i][1])
 end
 -- layout (1920 x 1080 units, origin in the middle)
 local CX0,CW=-680,1360          -- the column
 local VY0,VY1=-300,438          -- the list viewport
 local RH,HH=88,70               -- row / heading heights (with the gap)
 function G.open(parent)
  if G.overlay or not parent then return end
  G.gfxRegroup()
  if not G.android and type(G.cfg)=='table' and tonumber(G.cfg.upscaler_ml)==1 then G.cfg.engine_upscaler='fsr4' end   -- [fsr4] shown as FSR 4
  G.parent=parent
  local o=LUI.UIButton.new();o.id='WZMAdvancedGraphics';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0) G.rootTap(o)
  rect(o,-1600,-900,3200,1800,0,0.94)   -- whole screen; a stretched image only covered the parent's safe area (Retroid)
  -- top bar: title, tabs (selected white with a yellow underline), build at the right
  rect(o,-1600,-540,3200,86,BLACK,0.98)
  text(o,G.android and 'SETTINGS' or 'PC SETTINGS',-930,-515,420,36,30,'l',YEL)
  local tw=0 for _,t in ipairs(G.tabs) do tw=tw+34+#t.name*16 end tw=tw+18*(#G.tabs-1)
  local tx=-math.floor(tw/2)   -- tabs centred, as on the main menu's top bar
  for ti,t in ipairs(G.tabs) do
   local idx=ti local w=34+#t.name*16 local sel=ti==G.tab
   text(o,t.name,tx,-514,w,34,28,'c',sel and WHITE or GREY)
   if sel then rect(o,tx+10,-462,w-20,5,YEL,1) end
   area(o,'WZMGfxTab'..ti,tx,-536,w,80,function() G.tab=idx;G.gfxTop=1;G.navFocus.gfx='WZMGfxTab'..idx;G.close();G.open(G.parent) end,true)
   tx=tx+w+18
  end
  text(o,(G.android and G.cfg and G.cfg.build) and ('RECOMP MOD | BUILD '..tostring(G.cfg.build)) or 'RECOMP MOD',510,-512,420,30,24,'r',GREY)
  rect(o,-1600,-456,3200,4,YEL,1)
  rect(o,-900,-452,1800,992,PANEL,0.92)
  local tab=G.tabs[G.tab] or G.tabs[1]
  text(o,tab.name,CX0,-418,900,64,58,'l',WHITE)
  text(o,G.android and ('RECOMP MOD BUILD '..tostring(G.cfg and G.cfg.build or '?')..'. B / BACK CLOSES THIS PAGE.') or 'SAVED TO WZM_SETTINGS.INI. F10 OPENS THIS MENU ANYWHERE, ESC / B CLOSES IT.',CX0,-348,CW,28,21,'l',GREY)
  -- the rows: from line G.gfxTop as many as fit
  local L=lines(tab);local n=#L
  local function hgt(l) return l.head and HH or RH end
  local VH=VY1-VY0
  local maxTop=n do local h=0 for i=n,1,-1 do h=h+hgt(L[i]) if h>VH then break end maxTop=i end end
  G.gfxTop=math.max(1,math.min(G.gfxTop or 1,maxTop))
  G.gfxLines,G.gfxMaxTop=L,maxTop
  -- keep the row the controller moved to in view (with its heading when it is the first of a section)
  local want=G.gfxWant;G.gfxWant=nil
  if want then
   if L[want-1] and L[want-1].head then want=want-1 end
   if want<G.gfxTop then G.gfxTop=want
   else local h=0 for i=G.gfxTop,G.gfxWantEnd or want do h=h+hgt(L[i] or {}) end
    local e=G.gfxWantEnd or want
    while h>VH and G.gfxTop<e do h=h-hgt(L[G.gfxTop]);G.gfxTop=G.gfxTop+1 end end
   G.gfxTop=math.max(1,math.min(G.gfxTop,maxTop))
  end
  G.gfxWantEnd=nil
  local y=VY0
  for i=G.gfxTop,n do
   local l=L[i] local h=hgt(l)
   if y+h>VY1+4 then break end
   if l.head and (not L[i+1] or y+h+hgt(L[i+1])>VY1+4) then break end   -- no heading without a row under it
   if l.head then
    text(o,l.head,CX0,y+24,700,38,32,'l',YEL)
    if l.note then local hx=CX0+#l.head*20+40 text(o,l.note,hx,y+34,CX0+CW-hx,24,18,'l',GREY) end
   else
    local r=l local rh=RH-8 local id='WZMGfxRow_'..tostring(r.key or r.kb)
    local f=tostring(G.navFocus.gfx or '')
    local foc=f==id or (r.kb~=nil and f:sub(-#r.kb-1)=='_'..r.kb and f:find('^WZMKb')~=nil)
    rect(o,CX0,y,CW,rh,ROW,0.96)
    if foc and G.navShown then rect(o,CX0,y,6,rh,YEL,1) end
    local desc=r.num and numDesc(r) or G.DESC[r.key] if r.note then desc=(desc and (desc..' - ') or '')..string.lower(r.note) end
    if r.key=='bo6_guns' and G.bo6Held() then desc='turned off after two failed starts - ON tries again after a restart' end
    if desc then desc=string.upper(string.sub(desc,1,1))..string.sub(desc,2) end
    if desc and not r.kb then
     text(o,r.label,CX0+30,y+14,760,32,28,'l',WHITE)
     text(o,desc,CX0+30,y+50,800,24,20,'l',GREY)
    else text(o,r.label,CX0+30,y+math.floor((rh-28)/2),480,32,28,'l',WHITE) end
    local fx=CX0+CW-26-440
    if r.kb then
     local cap=G.cfg.kb_capture==r.kb local add=tonumber(G.cfg.kb_capture_add)==1
     local cur=cap and (add and 'PRESS A KEY / BUTTON TO ADD' or 'PRESS A KEY / BUTTON') or tostring(G.cfg['kb_'..r.kb] or '-')
     if cur=='none' or cur=='' then cur='-' end
     rect(o,CX0+500,y+12,430,rh-24,cap and YEL or FIELD,cap and 0.35 or 1)
     text(o,string.upper(cur),CX0+520,y+math.floor((rh-24)/2),410,28,24,'l',WHITE)
     local a=r.kb local bx=CX0+CW-26-396
     for _,b in ipairs({{'SET',function()G.cmd('kb_capture',a)end,cap and not add},{'ADD',function()G.cmd('kb_add',a)end,cap and add},{'RESET',function()G.cmd('kb_reset',a)end,false}}) do
      local bid='WZMKb'..b[1]:sub(1,1)..b[1]:sub(2):lower()..'_'..a
      rect(o,bx,y+12,124,rh-24,b[3] and YEL or BTN,1)
      text(o,b[1],bx,y+math.floor((rh-22)/2),124,26,22,'c',b[3] and DARKT or WHITE)
      area(o,bid,bx,y+12,124,rh-24,b[2],true)
      bx=bx+136
     end
    elseif r.num then
     local st=r.num[3] local bw,vw=84,150 local x=CX0+CW-26-6*(bw+6)-vw local my=y+math.floor(rh/2)
     local typing=G.cfg.num_key==r.key
     local function b(d) local dd=d
      rect(o,x,y+12,bw,rh-24,BTN,1);text(o,(d>0 and '+' or '-')..string.format('%g',math.abs(d)),x,my-12,bw,26,21,'c',WHITE)
      area(o,id..(d>0 and '_U' or '_D')..math.abs(d),x,y+12,bw,rh-24,function() numAdd(r,dd) end) x=x+bw+6 end
     b(-st[1]) b(-st[2]) b(-st[3])
     rect(o,x,y+12,vw-6,rh-24,typing and YEL or FIELD,typing and 0.35 or 1)
     text(o,typing and (tostring(G.cfg.num_text or '')..'_') or numText(r,G.cfg[r.key]),x,my-14,vw-6,30,26,'c',WHITE)
     local ty=function() if not G.android then G.cmd('kb_number',r.key) end end
     area(o,id..'_V',x,y+12,vw-6,rh-24,ty) x=x+vw
     b(st[3]) b(st[2]) b(st[1])
     G.navAdd(o,id,CX0,y,CW,rh,ty)
    elseif isSwitch(r) then
     local on=same(rowValue(r),1)
     local onv,offv for _,op in ipairs(r.opts) do if op[2]=='ON' then onv=op[1] else offv=op[1] end end
     local sx=CX0+CW-26-96 local my=y+math.floor(rh/2)
     text(o,on and 'ON' or 'OFF',sx-100,my-14,84,28,24,'r',on and YEL or GREY)
     rect(o,sx,my-20,96,40,on and YEL or SW_OFF,1)
     rect(o,on and (sx+58) or (sx+6),my-14,32,28,on and DARKT or GREY,1)
     local act=function() G.set(r.key,on and offv or onv) end
     area(o,id..'_A',CX0,y,CW,rh,act)
     G.navAdd(o,id,CX0,y,CW,rh,act)
    else
     local i=optIndex(r) local v=i and r.opts[i][2] or string.upper(tostring(G.cfg[r.key] or '-'))
     local my=y+math.floor(rh/2)
     rect(o,fx,y+12,440,rh-24,FIELD,1)
     text(o,'<',fx+4,my-15,46,30,26,'c',GREY)
     text(o,'>',fx+390,my-15,46,30,26,'c',GREY)
     text(o,v,fx+50,my-13,340,28,24,'c',WHITE)
     local nx=function() G.gfxStep(r,1) end
     area(o,id..'_A',CX0,y,fx-CX0,rh,nx)
     area(o,id..'_P',fx,y,80,rh,function() G.gfxStep(r,-1) end)
     area(o,id..'_V',fx+80,y,280,rh,nx)
     area(o,id..'_N',fx+360,y,80,rh,nx)
     G.navAdd(o,id,CX0,y,CW,rh,nx)
    end
   end
   y=y+h
  end
  -- scroll bar (only when the list is longer than the view)
  if maxTop>1 then
   local tot=0 for i=1,n do tot=tot+hgt(L[i]) end
   local th=math.max(60,math.floor(VH*VH/tot))
   local ty=VY0+math.floor((VH-th)*(G.gfxTop-1)/math.max(1,maxTop-1))
   rect(o,CX0+CW+26,VY0,4,VH,4210752,1);rect(o,CX0+CW+24,ty,8,th,YEL,1)
  end
  G.tsAdd(o,CX0,VY0,CW,VH,RH,false,function(d) G.gfxScroll(d) end)
  rect(o,-220,460,440,60,YEL,1);text(o,'DONE',-220,474,440,32,28,'c',DARKT)
  area(o,'WZMGfxDone',-220,460,440,60,function()G.finish()end,true)
  o:registerEventHandler('button_secondary',function()G.finish();return true end)
  G.overlay=o;G.overlayTop=G.topName;parent:addElement(o)
 end
 function G.gfxScroll(d)
  local t=math.max(1,math.min(G.gfxMaxTop or 1,(G.gfxTop or 1)+d))
  if t~=G.gfxTop then G.gfxTop=t;if G.overlay then G.close();G.open(G.parent) end end
 end
 -- [gfxui] MATCH RULES in the settings page's layout (2026-12-13, user: "the game rules page is cluttered"): one column
 -- of rows under section headings, each with a short description and a value field "<  VALUE  >" (GAME = the mode's
 -- own value); the list scrolls like the settings page. Called by G.playOpen (kind 'rules') with
 -- a = {cur=function(r) -> value or nil, set=function(r,v), ro=true for a lobby guest, deny=function(), reopen=function(),
 --      mode='TEAM DEATHMATCH', note='...'}
 G.RULEHEADS={rule_movement='MOVEMENT',rule_tpp='CAMERA',rule_time='LIMITS',rule_health='PLAYERS',rule_killstreaks='LOADOUT AND HUD'}
 G.RULEDESC={
  rule_movement='Sprint, slide and dive in every direction',
  rule_tpp='Everybody plays with the camera behind the operator',
  rule_time='How long a match lasts',
  rule_score='Points that end the match',
  rule_wins='Rounds a side has to win (modes with rounds)',
  rule_lives='Lives per player (modes with lives)',
  rule_health='Health of every player; the game\'s own value is 100',
  rule_respawn='Seconds before you are back after a death',
  rule_ff='What shooting a team mate does',
  rule_hardcore='Less health, almost no HUD, friendly fire on',
  rule_headshots='Only shots to the head do damage',
  rule_killstreaks='Killstreaks you earn can be called in',
  rule_perks='The perks of the loadouts work',
  rule_killcam='The replay of your death',
  rule_radar='The minimap always shows every enemy',
 }
 -- [gfxui] a page body in the settings page's layout (2026-12-13; MATCH RULES and BOT SETTINGS): one column of rows under
 -- section headings, each with a short description and a value field "<  VALUE  >", scrolling like the settings page.
 -- a = {title, note, lines = { {head='...'} | {id, label, desc, opts={{value,label},...}, cur=value, set=function(v),
 --      dim=true (show the first option grey: GAME), free=true (allowed for a lobby guest)} },
 --      foot = { {id, label, action, yellow} } (centred at the bottom), ro, deny, reopen}
 local function hgtL(l) return l.head and HH or RH end
 function G.listPage(o,a)
  -- [ui2] in the new look: the page's bar is above it (with BACK), rows on the left like every other list
  local C=G.UC local CX0,CW,VY0,VY1=-904,1780,-322,424
  local PANEL,ROW,FIELD,GREY,WHITE=C.bg,C.card,C.btn,C.gr,C.wh
  local L=a.lines local n=#L local VH=VY1-VY0
  if G.listKind~=a.kind then G.listKind=a.kind;G.listTop=1;G.listFocus=nil end
  if G.listFocus then G.navFocus.play=G.listFocus end   -- G.playOpen (every redraw) clears the focus
  G.listFor=o
  rect(o,-1600,-452,3200,1400,PANEL,1)
  G.ut(o,a.title or '',CX0,-424,1100,46,38,'l',WHITE)
  G.ut(o,a.note or '',CX0,-370,CW,26,20,'l',GREY)
  local maxTop=n do local h=0 for i=n,1,-1 do h=h+hgtL(L[i]) if h>VH then break end maxTop=i end end
  G.listTop=math.max(1,math.min(G.listTop or 1,maxTop))
  local want=G.listWant;G.listWant=nil
  if want and L[want] then
   if L[want-1] and L[want-1].head then want=want-1 end
   if want<G.listTop then G.listTop=want
   else local h=0 for i=G.listTop,want do h=h+hgtL(L[i]) end while h>VH and G.listTop<want do h=h-hgtL(L[G.listTop]);G.listTop=G.listTop+1 end end
   G.listTop=math.max(1,math.min(G.listTop,maxTop))
  end
  G.listCtx={L=L,maxTop=maxTop,a=a}
  local y=VY0
  for i=G.listTop,n do
   local l=L[i] local h=hgtL(l)
   if y+h>VY1+4 then break end
   if l.head and (not L[i+1] or y+h+hgtL(L[i+1])>VY1+4) then break end
   if l.head then G.uhead(o,l.head,CX0,y+32,900)
   else
    local r=l local rh=RH-8 local id='WZMList_'..r.id
    rect(o,CX0,y,CW,rh,ROW,0.96)
    if G.navFocus.play==id and G.navShown then G.ubox(o,CX0,y,CW,rh,YEL,3) end
    if r.desc and r.desc~='' then
     text(o,r.label,CX0+30,y+14,760,32,28,'l',WHITE)
     text(o,r.desc,CX0+30,y+50,820,24,20,'l',GREY)
    else text(o,r.label,CX0+30,y+math.floor((rh-28)/2),760,32,28,'l',WHITE) end
    local opts=r.opts or {} local idx=1
    for j,op in ipairs(opts) do if r.cur~=nil and op[1]==r.cur then idx=j end end
    local fx=CX0+CW-26-440 local my=y+math.floor(rh/2)
    rect(o,fx,y+12,440,rh-24,FIELD,1)
    text(o,'<',fx+4,my-15,46,30,26,'c',GREY);text(o,'>',fx+390,my-15,46,30,26,'c',GREY)
    text(o,opts[idx] and opts[idx][2] or '-',fx+50,my-13,340,28,24,'c',(r.dim and idx==1) and GREY or (r.dim and YEL or WHITE))
    local li=i
    local function stepf(d)
     if a.ro and not r.free then return a.deny() end
     if #opts==0 then return end
     local j=((idx-1+d)%#opts)+1 r.set(opts[j][1]);G.listWant=li;G.listFocus=G.navFocus.play;a.reopen()
    end
    local nx=function() stepf(1) end
    area(o,id..'_A',CX0,y,fx-CX0,rh,nx)
    area(o,id..'_P',fx,y,80,rh,function() stepf(-1) end)
    area(o,id..'_V',fx+80,y,280,rh,nx)
    area(o,id..'_N',fx+360,y,80,rh,nx)
    G.navAdd(o,id,CX0,y,CW,rh,nx)
    r._step=stepf
   end
   y=y+h
  end
  if maxTop>1 then
   local tot=0 for i=1,n do tot=tot+hgtL(L[i]) end
   local th=math.max(60,math.floor(VH*VH/tot))
   local ty=VY0+math.floor((VH-th)*(G.listTop-1)/math.max(1,maxTop-1))
   rect(o,CX0+CW+26,VY0,4,VH,4210752,1);rect(o,CX0+CW+24,ty,8,th,YEL,1)
  end
  G.tsAdd(o,CX0,VY0,CW,VH,RH,false,function(d) G.listScroll(d) end)
  -- the buttons at the bottom: the first one yellow (BACK), centred together
  local F={} for _,f in ipairs(a.foot or {}) do if not f[4] then F[#F+1]=f end end   -- BACK is in the bar
  for i,f in ipairs(F) do G.ubtn(o,f[1],f[2],CX0+(i-1)*320,440,300,56,false,f[3],22) if G.navFocus.play==f[1] and G.navShown then G.ubox(o,CX0+(i-1)*320,440,300,56,YEL,3) end end
  G.uLegend(o,'LEFT / RIGHT  CHANGE      B  BACK')
  G.listFoot=F
 end
 function G.listScroll(d)
  local c=G.listCtx if not c then return end
  local t=math.max(1,math.min(c.maxTop or 1,(G.listTop or 1)+d))
  if t~=G.listTop then G.listTop=t;c.a.reopen() end
 end
 G.gfxHasKb=function() local t=G.tabs[G.tab] return t and (t.hasKb or t.name=='KEYS') end
 end
 -- LAN PLAY (System Link): host a match on this PC or join one on the home network. It replaces the game's MW2 System
 -- Link menus (their server browser is missing from the mobile build). Host: the game's private party, started with
 -- xstartprivateparty, and the Lab's own match start. Join: the browser's native search / join, run by
 -- runtime/lab_offline.c ("lan:" lines; the found games come back as cfg.lan_list, info strings with | separators).
 G.lan=G.lan or {map=1,mode=1,bots=0,list={},gen=-1}
 local function lanN(t,h) for k,v in pairs(t) do if tostring(k):find(h,1,true) then return v end end error('missing '..h) end
 local function lanExec(cmd) return lanN(Engine,'b81a5136c5503e4')(cmd) end
 local function lanField(info,key) return tostring(info):match('|'..key..'|([^|]*)') end
 local function lanMaps() return rawget(_G,'ProjectWZMMPMaps') or {} end
 local function lanModes()
  local l={} for _,m in ipairs(rawget(_G,'ProjectWZMMPModes') or {}) do if not m.test or rawget(_G,'ProjectWZMMoreModes')==true then l[#l+1]=m end end   -- [moremodes]
  return #l>0 and l or {{ref='war',name='TEAM DEATHMATCH'}} end
 -- [poinomodes] false = this entry of the map list does not offer the mode (Storage Town / Vacant; online Nuketown is Hardhat, all modes)
 function G.lanModeOK(map,mode) return not (map and mode and map.nomodes and map.nomodes[mode.ref] and (map.locale or 0)<200) end
 function G.lanState()
  -- host: Lobby.AreWePrivatePartyHost is not registered under that name in this build (the call always failed, so
  -- the host's START MATCH thought it was a guest once someone had joined: "start pressed in a joined lobby").
  -- Use it if it ever exists; otherwise our own state: we pressed HOST and have not joined anyone since.
  local host,members=nil,1
  pcall(function() local f=Lobby.AreWePrivatePartyHost if type(f)=='function' then host=f(0) and true or false end end)
  if host==nil then host=(G.lan.hosting and not G.lan.joined) and true or false end
  pcall(function() members=tonumber(Lobby.GetCurrentNumLobbyMembers(0)) or 1 end)
  return host,members
 end
 function G.lanHost()
  -- what the game's own Lobby.OpenSystemLinkLobby does, without its MW2 menu: system-link dvars, a private party, and
  -- xstartlobby (the lobby server: it answers the other PCs' LAN search with islobby 1 and starts the match later)
  pcall(Lobby.SetupSystemLinkDvars,0)
  local ok,err=pcall(lanExec,'xstartprivateparty')
  -- [lobbymax] (2026-12-15, ticket #0081) xstartlobby makes the lobby with the player limit dvar of that moment (lobby party
  -- 0x5da2db8 +0x51ec0). It is 16 at start-up, but STOP HOSTING / leaving a lobby (xstopprivatematchlobby) sets it to the
  -- private party's 6, so every later HOST in the same run made a 6-player lobby: host + 5, then "room is full" (S21 FE:
  -- max 16 / 6 / 16 with this line). The Lab's match start sets its own value later (MP 12, BR bots + host).
  pcall(function() lanN(Dvar,'2414681ecab880f')('#x3818c699a5caaee4f',16) end)
  if ok then ok,err=pcall(lanExec,'xstartlobby') end
  G.lan.hosting=true;G.lan.status=ok and 'HOSTING. OTHER PCS CAN NOW FIND THIS GAME UNDER SEARCH.' or ('COULD NOT HOST: '..tostring(err))
  G.pending[#G.pending+1]='lan:lobby_hosting=1'   -- [lobbykeep] kept natively: every match gives the menus a new Lua state
  G.log[#G.log+1]='log:lan: host '..(ok and 'started' or ('failed '..tostring(err)))
  G.lanRefresh()
 end
 function G.lanStop()
  -- (2026-12-05) no xstopprivateparty any more: it stopped the player's own private party, so the member list kept showing the
  -- old lobby (a guest stayed in the host's lobby party anyway). The lobby itself is closed / left in G.lobbyLeft ([lobby]).
  G.lan.hosting=false;G.lan.joined=nil;G.lan.status='LEFT THE LAN LOBBY.'
  G.pending[#G.pending+1]='lan:lobby_hosting=0'   -- [lobbykeep]
  G.log[#G.log+1]='log:lan: left the party';G.lanRefresh()
 end
 function G.lanSearch()
  G.lan.searching=true;G.lan.status='SEARCHING THE HOME NETWORK...'
  G.pending[#G.pending+1]='lan:search';G.lanRefresh()
 end
 function G.dvStr(h,v) for k,f in pairs(Dvar or {}) do if tostring(k):find('e3cb005036e0c0f',1,true) then return (pcall(f,h,v)) end end return false end   -- a string dvar
 -- [nkguest] (2026-12-23) the game's name of a Nuketown lobby is mp_mgl_hardhat: a joining player began to load the real Hardhat, and the
 -- switch in the middle of that load left Nuketown without sky, ground and walls. The host's pick is in its search answer already.
 function G.joinArea(name)
  local hn=G.lobbyNorm(name)
  for _,e in ipairs(type(G.cfg)=='table' and type(G.cfg.lobby_infos)=='table' and G.cfg.lobby_infos or {}) do
   local age,h,p=tostring(e):match('^(%d+)|(.*)|([^|]*)$') local v=p and G.lobbyParse(p)
   if v and tonumber(age)<=120 and G.lobbyNorm(h)==hn then
    local f={} for _,m in ipairs(rawget(_G,'ProjectWZMOldMapsFound') or {}) do f[m]=true end
    if v.map=='mp_mgl_nuketown_winter' and f[v.map] then return 202 end
    if (v.map=='mp_mgl_nuketown_winter' or v.map=='mp_mgl_nuketown') and f.mp_mgl_nuketown then return 201 end
   end
  end
  return 0
 end
 -- [nomap] (2026-12-24) a guest without the host's classic map (Nuketown is Hardhat with another zone: the guest got the real Hardhat and
 -- stood outside the map): the join is refused, and in a lobby the guest is told once for each such map. Only these maps can be missing.
 G.MAPNAMES={mp_mgl_nuketown='NUKETOWN',mp_mgl_nuketown_winter='NUKETOWN',mp_mgl_catedral='CATEDRAL',mp_mgl_luxury='LUXURY',mp_scrapyard_mobile='SCRAPYARD',
  mp_mgl_shipment_iw9='SHIPMENT',mp_shoothouse2_mobile='SHOOT HOUSE',mp_mgl_favela_alt='BITVELA'}
 function G.mapNo(ref)   -- the name of a map that is not installed here, or nil
  local nm,l=G.MAPNAMES[ref],rawget(_G,'ProjectWZMOldMapsFound') if not nm or type(l)~='table' then return nil end
  for _,m in ipairs(l) do if m==ref or ref=='mp_mgl_nuketown_winter' and m=='mp_mgl_nuketown' then return nil end end   -- a host's winter edition: the normal one does (joinArea)
  return nm
 end
 function G.mapGet() return G.android and 'INSTALL IT ON THE START PAGE: EXTRAS.' or 'INSTALL IT IN THE LAUNCHER: CLASSIC MAPS.' end
 -- the host's pick from its search answer, as joinArea. Not known, or another host of this name (unnamed phones) has a map we have: no reason against it
 function G.joinNoMap(name)
  local hn,no=G.lobbyNorm(name)
  for _,e in ipairs(type(G.cfg)=='table' and type(G.cfg.lobby_infos)=='table' and G.cfg.lobby_infos or {}) do
   local age,h,p=tostring(e):match('^(%d+)|(.*)|([^|]*)$') local v=p and G.lobbyParse(p)
   if v and tonumber(age)<=20 and G.lobbyNorm(h)==hn then no=G.mapNo(v.map) if not no then return nil end end end
  if no then return 'YOU DON\'T HAVE THE MAP '..no..'.',G.mapGet() end
 end
 function G.mapNoTell(v)   -- a guest in the lobby: the host has picked a map that is missing here
  local nm=G.mapNo(v.map) if not nm then G.mapNoTold=nil return end
  if G.mapNoTold==v.map or G.lobbyDlg then return end
  if G.lobbyDlgShow({title='THE HOST CHOSE '..nm,why='YOU DON\'T HAVE THIS MAP.',sub=G.mapGet(),detail='LEAVE THE LOBBY BEFORE THE MATCH STARTS.',notice=true,secs=600,t=os.time()}) then
   G.mapNoTold=v.map G.log[#G.log+1]='log:lobby: the host\'s map '..v.map..' is not installed here' end
 end
 function G.lanJoin(i,name)
  G.lan.joined=name;G.lan.status='JOINING '..tostring(name)..'...'
  do local ok,a=pcall(G.joinArea,name) G.pending[#G.pending+1]='lan:lobby_area='..(ok and a or 0) end   -- [poilan] nothing left of an own match   [nkguest] 201 / 202 = the host has Nuketown
  G.pending[#G.pending+1]='lan:join='..(i-1);G.lanRefresh()
 end
 function G.lanStart()
  local map=lanMaps()[G.lan.map] or {ref='mp_mgl_slaughterhouse'}
  local mode=lanModes()[G.lan.mode] or {ref='war'}
  if G.noVd(map.ref) then G.lan.status='THIS MAP NEEDS BO6 GUNS OFF.' G.lanRefresh() return end   -- [bo6vd] an area of Verdansk
  if not G.lanModeOK(map,mode) then mode={ref='war',name='TEAM DEATHMATCH'} end   -- [poinomodes]
  local b=G.lan.bots or 0
  -- [modeleft] nothing left of the match before (its sub-mode, scripts, map, bot director): the Lab's start does the same
  local ref=(function() local rm=rawget(_G,'ProjectWZMRealMap') return type(rm)=='function' and (rm(map.ref)) or map.ref end)()
  local ms=rawget(_G,'ProjectWZMMatchStart')
  local function switches() if type(ms)=='table' and ms.lanSwitches then local k,e=ms.lanSwitches(mode.ref) if not k then G.log[#G.log+1]='log:lan: match switches: '..tostring(e) end else G.dvStr('#x37611a2790a0bf7fe','') end end
  switches()
  local lab=rawget(_G,'ProjectWZMLocalCustomization') lab=type(lab)=='table' and lab or {}
  local dA,dO=tonumber(lab.botDifficultyAllies) or tonumber(lab.botDifficulty) or 0,tonumber(lab.botDifficultyOpponents) or tonumber(lab.botDifficulty) or 0
  local d1,d2=dA,dO if (G.side and G.side() or 0)~=1 then d1,d2=dO,dA end if mode.ffa then d1,d2=dO,dO end   -- team 1 = KorTac = Enemy
  G.pending[#G.pending+1]='lan:lobby_mpstart='..ref..':'..(d1==5 and 1 or 0)..':'..(d2==5 and 1 or 0)
  local ok,err=pcall(function()
   lanN(Dvar,'2414681ecab880f')('#x3818c699a5caaee4f',12)
   lanN(Dvar,'2414681ecab880f')('#x33c4bfc3d1fd6467f',-1)
   lanN(MatchRules,'e859fda0484d3de')(mode.base or mode.ref)   -- [modeleft] BIT PARTY, SURVIVAL and ZOMBIE ROUNDS run on another mode's rules
   lanN(MatchRules,'4ab57db91146f919')(1)
   MLG.SetUsingMLGRules(false)
   -- the RULES page and what a mode needs of its own (Gunfight's loadouts, Survival, Zombie Rounds): as the Lab's start (2026-12-23)
   if type(ms)=='table' and ms.modeRules then local k,e=pcall(ms.modeRules,mode.ref) if not k then G.log[#G.log+1]='log:lan: rules: '..tostring(e) end end
   lanN(Lobby,'e91bda4a0c29fab')(Lobby.BotTeams.FFA,0)
   -- per-team bots from the BOTS page: your side's bots on your team (KorTac = team 1 = Enemy, SpecGru = team 2 = Friendly)
   local t1,t2=math.floor(b/2),b-math.floor(b/2)
   if G.lan.allies and G.lan.opp then
    if (G.side and G.side() or 0)==1 then t1,t2=G.lan.allies,G.lan.opp else t1,t2=G.lan.opp,G.lan.allies end
   end
   lanN(Lobby,'e91bda4a0c29fab')(Lobby.BotTeams.Friendly,t2)
   lanN(Lobby,'e91bda4a0c29fab')(Lobby.BotTeams.Enemy,t1)
   for k,d in pairs({Friendly=d2,Enemy=d1,FFA=dO}) do pcall(function() lanN(Lobby,'398f97ff7edb8b4')(Lobby.BotTeams[k],math.min(d,3)) end) end   -- [modeleft]
   lanN(Dvar,'e3cb005036e0c0f')('#x3ef237da69bb64ef6',type(ms)=='table' and ms.tierMap and ms.tierMap(ref) or ref)   -- [poi]; Verdansk under its tier's name, or STORAGE TOWN / VACANT stay in "loading" (2026-12-23)
   lanExec('xupdatepartystate')
   lanN(Lobby,'5f9b0f2b5d6708c')(true)
  end)
  do local a=tonumber(map.locale) or 0 G.pending[#G.pending+1]='lan:lobby_area='..a end   -- [nkguest] 201 / 202 = Nuketown, its winter edition   -- [poilan] Storage Town / Vacant: this start has no start line that carries the area
  G.log[#G.log+1]='log:lan: start '..tostring(map.ref)..' '..tostring(mode.ref)..' bots '..b..(ok and '' or (' failed '..tostring(err)))
  if not ok then G.lan.status='COULD NOT START: '..tostring(err);G.lanRefresh();return end
  G.lan.status='STARTING '..tostring(map.name or map.ref)..'...';G.lanRefresh()
  LUI.primaryRoot:Wait(1500).onComplete=function() switches() pcall(MP_COMMON.StartPrivateMatch,0) end
 end
 -- opened from the game's SELECT MODE menu (defaultLua.lua, LAN PLAY): start with its multiplayer map and mode
 function G.lanFrom(lab,maps,modes)
  if type(lab)~='table' then return end
  for i,m in ipairs(maps or {}) do if m.ref==lab.selectedMap then G.lan.map=i end end
  for i,m in ipairs(modes or {}) do if m.ref==lab.mpMode then G.lan.mode=i end end
 end
 function G.lanBack()
  G.lanClose();G.pending[#G.pending+1]='lan:poll=0'
  local lab=rawget(_G,'ProjectWZMLocalCustomization')
  if type(lab)=='table' and lab.openModeMenu then pcall(lab.openModeMenu,'mp') end
 end
 function G.lanClose()
  local o=G.lanOverlay;G.lanOverlay=nil
  if o then pcall(function()o:RemoveFromParent()end)end
 end
 function G.lanRefresh() G.lanLate=nil if G.lanOverlay then local p=G.lanParent;G.lanClose();G.lanOpen(p) end end
 function G.lanOpen(parent)
  if G.lanOverlay or not parent then return end
  G.lanParent=parent
  local host,members=G.lanState();G.lan.members=members;G.lan.isHost=host
  local o=LUI.UIButton.new();o.id='WZMLanPlay';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0) G.rootTap(o)
  local C=G.UC G.navItems[o]=G.navItems[o] or {}   -- [ui2]
  local bg=rect(o,-1600,-900,3200,1800,C.bg,1)   -- whole screen; a stretched image only covered the parent's safe area (Retroid)
  G.ubar(o,'LAN PLAY',function() G.lanBack() end)
  -- (Luka 2026-12-19 "clean that up too") left: your own game (picture, map, mode, bots, HOST), right: the games found and SEARCH
  local maps,modes=lanMaps(),lanModes() local ut=G.ut
  if G.lan.map>#maps then G.lan.map=1 end
  if G.lan.mode>#modes or not G.lanModeOK(maps[G.lan.map],modes[G.lan.mode]) then G.lan.mode=1 end   -- [poinomodes] 1 = Team Deathmatch
  local mp=maps[G.lan.map];local md=modes[G.lan.mode] local guest=not host and members>1 local own=G.lan.hosting and host
  G.uhead(o,'YOUR GAME',-904,-424,1108,own and (members..(members==1 and ' PLAYER' or ' PLAYERS')..' IN YOUR LOBBY') or nil,C.ye)
  rect(o,-904,-384,690,388,C.card,1) if mp then G.mapImage(o,mp.ref,-904,-384,690,388) end
  rect(o,-904,-84,690,88,C.bg,0.82) ut(o,mp and mp.name or '-',-882,-76,646,42,34,'l',C.wh) ut(o,md and md.name or '-',-882,-34,646,28,22,'l',C.ye)
  local function card(k,label,right) local y=-384+(k-1)*133 rect(o,-202,y,406,122,C.card,1) ut(o,label,-184,y+12,200,24,19,'l',C.gr) if right then ut(o,right,-14,y+12,200,24,19,'r',C.dim) end return y+50 end
  local function cycler(k,label,cur,n,name,setf)
   local y=card(k,label,n>0 and (cur..' / '..n) or nil)
   G.ubtn(o,'WZMLan_'..label..'_prev','<',-190,y,56,58,false,function()setf(((cur-2)%math.max(n,1))+1)end,30)
   ut(o,name,-130,y+(#name>18 and 18 or 15),262,30,#name>18 and 17 or 23,'c',C.wh)
   G.ubtn(o,'WZMLan_'..label..'_next','>',136,y,56,58,false,function()setf((cur%math.max(n,1))+1)end,30)
  end
  cycler(1,'MAP',G.lan.map,#maps,mp and mp.name or '-',function(v)G.lan.map=v;G.lanRefresh()end)
  cycler(2,'MODE',G.lan.mode,#modes,md and md.name or '-',function(v)   -- [poinomodes] step over the modes this map does not offer
   local d=(v==G.lan.mode%#modes+1) and 1 or -1 for _=1,#modes do if G.lanModeOK(mp,modes[v]) then break end v=(v-1+d)%#modes+1 end
   G.lan.mode=v;G.lanRefresh()end)
  do local y=card(3,'BOTS') for i,v in ipairs({0,2,4,6,10}) do local val=v
   G.ubtn(o,'WZMLan_bots_'..v,tostring(v),-190+(i-1)*77,y,74,58,G.lan.bots==v,function()G.lan.bots=val;G.lanRefresh()end,24) end end
  if own then
   -- (2026-12-05) START MATCH starts at once and then shows the start's phase and time (G.scPress); the page is rebuilt
   -- often, the button is drawn from G.sc
   G.lanStartEl=G.scEl(button(o,'WZMLanStart','START MATCH',-904,24,690,76,true,function()G.scPress('lan',nil,function()G.lanStart()end)end,30));G.scRedraw()
   G.ubtn(o,'WZMLanStop','STOP HOSTING',-202,24,406,76,false,function()G.lanStop()end,24)
  elseif guest then
   G.ubtn(o,'WZMLanLeave','LEAVE LOBBY',-904,24,1108,76,false,function()G.lanStop()end,26)
  else
   G.ubtn(o,'WZMLanHost','HOST LAN LOBBY',-904,24,1108,76,true,function()G.lanHost()end,30)
  end
  if guest and G.lobbyView then   -- [lobby] the host's match
   local s1,s2,s3=G.playSummary() rect(o,-904,120,1108,178,C.card,1)
   ut(o,G.lobbyHostLabel(),-884,132,1068,30,22,'l',C.ye) ut(o,s1..'  |  '..s2,-884,170,1068,30,22,'l',C.wh) ut(o,s3,-884,206,1068,28,20,'l',C.gr)
   ut(o,'RULES: '..G.rulesSummary(),-884,242,1068,28,20,'l',C.gr)
  else
   for k,t in ipairs({{'ONE PLAYER HOSTS','PICK MAP, MODE AND BOTS'},{'THE OTHERS JOIN','SEARCH ON THE SAME NETWORK'},{'THE HOST STARTS','WHEN EVERYBODY IS IN'}}) do local x=-904+(k-1)*373
    rect(o,x,120,362,92,C.card,1) ut(o,tostring(k),x+16,138,40,56,44,'l',C.dim) ut(o,t[1],x+62,138,290,28,21,'l',C.wh) ut(o,t[2],x+62,170,290,24,17,'l',C.gr) end
  end
  local st=G.lan.status if guest then st='IN A LAN LOBBY ('..members..' PLAYERS). THE HOST STARTS THE MATCH.' end
  if st then ut(o,st,-904,434,1108,30,21,'l',C.gr) end
  -- right: the games found
  local list=G.lan.list or {} local shown=0 local RX,RW=228,676
  local hidV,hidS,hidSec,hidLog=0,0,nil,{}   -- [channel] games of another version / [section] of another side: not listed
  for i,info in ipairs(list)do if shown>=8 then break end
   local fit,why=G.lanFits(info)
   if not fit then if why=='side' then hidS=hidS+1 hidSec=hidSec or G.secInfo(info) else hidV=hidV+1 end
    hidLog[#hidLog+1]=tostring(lanField(info,'hostname') or '?')..' ('..(why=='side' and ('side '..tostring(G.secInfo(info) or G.secInfoMap(info))) or ('version '..tostring(tostring(info):match('|wzv|([^|]*)') or 'none')))..')' end
   if fit then shown=shown+1
   local idx=i
   local name=lanField(info,'hostname') or lanField(info,'gamertag') or ('GAME '..i)
   local extra=(G.mapPlain(lanField(info,'mapname')) or '')..'   '..(lanField(info,'gametype') or '')
   local y=-384+(shown-1)*96
   rect(o,RX,y,RW,88,C.card,1)
   ut(o,G.ucut(string.upper(name),30),RX+20,y+14,480,32,25,'l',C.wh)
   ut(o,G.ucut(string.upper(extra),44),RX+20,y+50,480,26,18,'l',C.gr)
   G.ubtn(o,'WZMLanJoin'..i,G.lan.joined==name and 'JOINED' or 'JOIN',RX+RW-162,y+14,148,60,G.lan.joined~=name,function() if G.lanLate then return end G.lanJoin(idx,name) end,24)
   end
  end
  local hs=table.concat(hidLog,', ') if hs~=(G.lanHidLog or '') then G.lanHidLog=hs if hs~='' then G.log[#G.log+1]='log:lan: hidden: '..hs..'; ours '..tostring(G.wzvMine())..' '..tostring(G.secNow()) end end
  G.uhead(o,'GAMES ON YOUR NETWORK',RX,-424,RW,shown>0 and tostring(shown) or nil)
  if shown==0 then rect(o,RX,-384,RW,776,C.top,1)
   local a,b='NO GAMES YET','PRESS SEARCH WHILE THE HOST IS IN ITS LAN LOBBY'
   if hidS>0 then a=hidS..' GAME'..(hidS>1 and 'S' or '')..' FOUND IN '..G.secLabel(hidSec) b='SWITCH MODES ON THE START SCREEN TO SEE '..(hidS>1 and 'THEM' or 'IT')   -- [section] all on another side
   elseif hidV>0 then a=hidV..' GAME'..(hidV>1 and 'S' or '')..' OF ANOTHER VERSION' b='YOU CAN ONLY PLAY WITH PLAYERS ON THE SAME VERSION'   -- [channel]
   elseif G.lan.searching then a='SEARCHING...' b='IS THE HOST IN ITS LAN LOBBY?' end
   ut(o,a,RX,-32,RW,36,28,'c',C.wh) ut(o,b,RX,10,RW,26,19,'c',C.gr) end
  G.ubtn(o,'WZMLanSearch',G.lan.searching and 'SEARCH AGAIN' or 'SEARCH',RX,412,RW,72,false,function()G.lanSearch()end,26)
  o:registerEventHandler('button_secondary',function()G.lanBack();return true end)
  G.lanOverlay=o;G.lanTop=G.topName;parent:addElement(o)
  G.pending[#G.pending+1]='lan:poll=1'
 end
 -- (unused since LAN PLAY moved into SELECT MODE) a LAN PLAY button on the main menu
 function G.lanButton(menu)
  if G.lanBtnFor==menu then return end
  G.lanBtnFor=menu
  button(menu,'WZMLanPlayButton','LAN PLAY',-930,150,330,70,false,function()G.lanOpen(menu)end,26)
 end
 -- The "ADVANCED GRAPHICS" button on the game's Graphics settings page (top right, above the setting rows).
 function G.addButton(menu)
  if G.buttonMenu==menu then return end
  G.buttonMenu=menu
  button(menu,'WZMAdvancedGraphicsButton','ADVANCED GRAPHICS (PC)',300,-525,600,70,false,function()G.open(menu)end,24)
  G.log[#G.log+1]='log:advanced graphics button added to '..tostring(G.topName)
 end
 -- One-time probe (WZM_GFX_PROBE=1): dump what the game's graphics settings are made of to gfx_probe.txt -
 -- globals, settings-related tables, and the string constants of their functions (LuaJIT jit.util).
 function G.probe()
  local out={}
  local function w(s) out[#out+1]=s end
  local ju=nil
  pcall(function() ju=G.jitUtil() end)
  if not ju then local j=rawget(_G,'jit'); ju=j and j.util end
  w('jit.util='..tostring(ju~=nil)..' jit='..tostring(rawget(_G,'jit')~=nil))
  local seen={}
  local function consts(f,depth,prefix)
   if not ju or depth>4 then return end
   local ok,info=pcall(ju.funcinfo,f)
   if not ok or type(info)~='table' then return end
   if seen[f] then return end; seen[f]=true
   w(prefix..'@'..tostring(info.source)..':'..tostring(info.linedefined)..'-'..tostring(info.lastlinedefined))
   local strs={}
   for i=1,(info.gcconsts or 0) do
    local ok2,k=pcall(ju.funck,f,-i)
    if ok2 then
     if type(k)=='string' then strs[#strs+1]=k
     elseif type(k)=='proto' or (type(k)~='table' and k~=nil) then consts(k,depth+1,prefix..'  ') end
    end
   end
   for i=0,(info.nconsts or 0)-1 do local ok3,k=pcall(ju.funck,f,i); if ok3 and type(k)=='number' then strs[#strs+1]='#'..tostring(k) end end
   if #strs>0 then w(prefix..'  K: '..table.concat(strs,' | ')) end
  end
  local function dumpTable(name,t,depth)
   if type(t)~='table' or seen[t] or depth>2 then return end
   seen[t]=true
   local keys={}
   for k,v in pairs(t) do keys[#keys+1]=k end
   table.sort(keys,function(a,b)return tostring(a)<tostring(b)end)
   for _,k in ipairs(keys) do
    local v=t[k]
    local line=name..'.'..tostring(k)..' : '..type(v)
    if type(v)=='string' or type(v)=='number' or type(v)=='boolean' then line=line..' = '..tostring(v) end
    w(line)
    if type(v)=='function' then consts(v,0,'    ')
    elseif type(v)=='table' then dumpTable(name..'.'..tostring(k),v,depth+1) end
   end
  end
  -- 1. globals
  local gk={}
  for k,v in pairs(_G) do gk[#gk+1]=tostring(k)..':'..type(v) end
  table.sort(gk); w('GLOBALS '..#gk..': '..table.concat(gk,' '))
  -- 2. settings-related globals
  local pat={'setting','graphic','quality','shadow','texture','device','tier','perf','video','render','resolution','fps','framerate','upscal','preset','bloom','fov'}
  for k,v in pairs(_G) do
   local n=tostring(k):lower()
   for _,p in ipairs(pat) do if n:find(p,1,true) then w('== '..tostring(k)); if type(v)=='table' then dumpTable(tostring(k),v,0) elseif type(v)=='function' then consts(v,0,'  ') end break end end
  end
  -- 3. menu builders whose name mentions settings
  local mb=rawget(_G,'MenuBuilder')
  if type(mb)=='table' then
   for tk,tv in pairs(mb) do
    if type(tv)=='table' then
     for k,v in pairs(tv) do
      local n=tostring(k):lower()
      if n:find('setting',1,true) or n:find('graphic',1,true) then w('== MenuBuilder.'..tostring(tk)..'.'..tostring(k)..' : '..type(v)); if type(v)=='function' then consts(v,0,'  ') end end
     end
    end
   end
  end
  -- 4. LUI menu definitions mentioning settings
  local lui=rawget(_G,'LUI')
  if type(lui)=='table' and type(lui.MenuTemplate)=='table' then w('LUI.MenuTemplate present') end
  for k,v in pairs(_G) do
   if type(v)=='table' and tostring(k):find('^[A-Z]') and not tostring(k):lower():find('setting',1,true) then
    for k2,v2 in pairs(v) do
     local n=tostring(k2):lower()
     if type(k2)=='string' and (n:find('graphic',1,true) or n:find('shadow',1,true) or n:find('texturequal',1,true) or n:find('devicetier',1,true) or n:find('qualitypreset',1,true)) then
      w('== '..tostring(k)..'.'..k2..' : '..type(v2))
      if type(v2)=='function' then consts(v2,0,'  ') elseif type(v2)=='table' then dumpTable(tostring(k)..'.'..k2,v2,1) end
     end
    end
   end
  end
  return out
 end

 -- element tree of a menu (ids, element kinds, text where readable) for the probe
 function G.tree(e,depth,out)
  if depth>14 or #out>4000 then return end
  local t=''
  pcall(function() if e.getText then t=tostring(e:getText()) end end)
  out[#out+1]=string.rep(' ',depth)..tostring(e.id)..(t~='' and (' "'..t..'"') or '')
  local c=e.getFirstChild and e:getFirstChild()
  while c do G.tree(c,depth+1,out); c=c:getNextSibling() end
 end

 -- Unlock the game's own Graphics settings (MobileSettingsGraphics). The phone profile pins Visual Quality to one
 -- level: OPTIONS.MobileInitMobileVisualQualityOptionData reads the allowed range from two device dvars
 -- (0x2e6ee1c811731c3b / 0x2e4bd7c8114cbe85, both 5 = "Very Low"); with the lower one at 0 the dropdown offers
 -- Peak, High, Medium, Low, Very Low. Anti-Aliasing is hidden while its dvar 0xaeffb2cca440e927 is 2 ("unsupported";
 -- 0 off, 1 on). The chosen values are reported to the native side ("set:game_*") and re-applied at start-up.
 local GAME={ {key='game_visual_quality',opt='MobileVisualQuality',init='MobileInitMobileVisualQualityOptionData',hex='7cd753216ba4e393'},
  {key='game_shadow_quality',init='MobileInitMobileShadowQualityOptionData',hex='d13c379878f78cae'},
  {key='game_fps_target',init='MobileInitFramerateCapOptionData',hex='185195a02693b3c5'},
  {key='game_resolution_mode',init='MobileInitMobileResolutionModeOptionData',hex='1a548efd2086eda2'},
  {key='game_upscaling',init='MobileInitMobileUpscalingQualityOptionData',hex='70e6f8a16fcfc0c4'},
  {key='game_aa',hex='aeffb2cca440e927'} }
 G.GAME=GAME
 -- LuaJIT's jit.util without require(): the game's first package loader looks for a file jit/util.lua, which does not
 -- exist. For a missing file WZM_Main waits for the render backend, and the backend can wait for the menu lock (critical
 -- section 0x37) that WZM_Main holds here: hang at "Signing into online platform" after a match (Retroid 2026-12-25).
 -- So no require() in our Lua for anything that is not one of the game's own files.
 function G.jitUtil()
  local p=rawget(_G,'package') local ld,pre=p and p.loaded,p and p.preload
  local ju=ld and ld['jit.util']
  if type(ju)~='table' and pre and type(pre['jit.util'])=='function' then ju=pre['jit.util']('jit.util') if type(ju)=='table' and ld then ld['jit.util']=ju end end
  if type(ju)~='table' then return nil end
  return ju
 end
 local function constOf(f,hex)
  local ju=G.jitUtil() if not ju then return nil end
  local info=ju.funcinfo(f)
  for i=1,(info.gcconsts or 0) do local ok,k=pcall(ju.funck,f,-i); if ok and tostring(k):find(hex,1,true) then return k end end
 end
 function G.unlock(cfg)
  if G.unlocked then return end
  local O=rawget(_G,'OPTIONS_DATA_GENERATED'); O=O and O.options
  local OP=rawget(_G,'OPTIONS'); local dv=rawget(_G,'Dvar')
  if not O or not OP or not dv or not O.MobileVisualQuality or not O.MobileAntiAliasing or not OP.MobileInitMobileVisualQualityOptionData then return end
  local vqInit=OP.MobileInitMobileVisualQualityOptionData
  local get,set
  for k,v in pairs(dv) do local n=tostring(k); if n:find('0622eaab59aa27e9b',1,true) then get=v elseif n:find('f2414681ecab880f',1,true) then set=v end end
  if not get or not set then return end
  G.dget,G.dset=get,set
  for _,g in ipairs(GAME) do
   local src=g.init and OP[g.init] or O.MobileAntiAliasing.value
   g.dvar=src and constOf(src,g.hex)
  end
  local vqMin=constOf(vqInit,'2e6ee1c811731c3b')
  G.vqMin=vqMin
  if vqMin then
   pcall(set,vqMin,0)
   local ok,t=pcall(vqInit,0)
   if ok and type(t)=='table' then for k,v in pairs(t) do if type(v)=='function' then O.MobileVisualQuality[k]=v end end end
  end
  local aa=GAME[6].dvar
  if aa and get(aa)==2 then pcall(set,aa,0) end
  O.MobileAntiAliasing.buildCondition=function() return true end
  -- re-apply the saved choices (the engine may have reset them from the device profile at start-up)
  local applied={}
  for _,g in ipairs(GAME) do
   local want=type(cfg)=='table' and tonumber(cfg[g.key]) or -1
   if g.dvar and want and want>=0 and get(g.dvar)~=want then pcall(set,g.dvar,want);applied[#applied+1]=g.key..'='..want end
   g.last=g.dvar and get(g.dvar)
  end
  do local want=type(cfg)=='table' and tonumber(cfg.game_fov) or -1
     if want and want>=60 then local ok,cur=pcall(G.fovGet); if ok and cur~=want and pcall(G.fovSet,want) then applied[#applied+1]='game_fov='..want end end end
  G.unlocked=true
  G.log[#G.log+1]='log:game graphics settings unlocked (visual quality '..tostring(GAME[1].dvar and get(GAME[1].dvar))..', anti-aliasing '..tostring(aa and get(aa))..')'..(#applied>0 and ('; re-applied '..table.concat(applied,' ')) or '')
 end
 -- report changes made in the game's own menu so they are saved
 function G.watch()
  if not G.unlocked then return end
  for _,g in ipairs(GAME) do
   if g.dvar then
    local v=G.dget(g.dvar)
    if v~=g.last then
     -- Only a change made in a settings menu is the player's choice. Anything else (the device profile applied again
     -- when a match loads, which also narrows the Visual Quality range back to the phone's level) gets the saved
     -- value put back instead of being saved.
     local want=type(G.cfg)=='table' and tonumber(G.cfg[g.key]) or -1
     local inSettings=G.topName and tostring(G.topName):lower():find('setting',1,true)
     -- [vqkeep] (2026-12-15, ticket #0075) with the game's graphics page skipped (skip_game_graphics, the default) the
     -- player cannot change these in the game's UI at all: our page saves its own changes (G.set, which also sets
     -- g.last). A match's device profile dropped Visual Quality to 3 just as Pause > Settings > Graphics opened, and
     -- that was saved as the player's choice (Very Low came back as Medium after the next restart). Same while our
     -- page is open on top of a settings menu.
     local skipGfx=type(G.cfg)~='table' or tonumber(G.cfg.skip_game_graphics)~=0
     if inSettings and (skipGfx or G.overlay) then inSettings=false end
     if not inSettings then
      if want and want>=0 and type(v)=='number' and v~=want then
       if g.key=='game_visual_quality' and G.vqMin then pcall(G.dset,G.vqMin,0) end
       pcall(G.dset,g.dvar,want); v=G.dget(g.dvar)
       G.log[#G.log+1]='log:'..g.key..' was changed outside the settings menu; saved value '..want..' restored'
      end
     elseif type(v)=='number' then G.pending[#G.pending+1]='set:'..g.key..'='..v end
     g.last=v
    end
   end
  end
 end

-- Main menu: hide the buttons that do nothing offline (Add Friends, the squad / private lobby panel, The Keep,
-- Battle Pass, Store). Gear Up, the mode card and Play stay. Widgets are rebuilt after a match, so each new one is
-- hidden once (marked on the widget).
 local function findId(w,id,d)
  d=d or 0 if d>12 or not w then return nil end
  local c=w:getFirstChild()
  while c do if c.id==id then return c end local x=findId(c,id,d+1) if x then return x end c=c:getNextSibling() end
 end
 -- NO FLASHING of the game's UI under our pages. A game widget we hide is pinned at alpha 0: its SetAlpha (and setAlpha,
 -- if there is one) is wrapped once on the instance, so the game's own clips / focus animations / data-model refreshes
 -- (all Lua calls) can't bring it back between two of our ticks (they did: everything was re-hidden only at 5 Hz, so
 -- the game's menus flashed through ours). The alpha the game asks for while pinned is kept (w._wzmPinA) and given
 -- back by G.nfUnpin. Only the pinning tag unpins (one widget can be hidden by two pages). G.nf counts per tag:
 -- reshow (a pinned / already hidden widget found visible again by a tick: what still flashes), blocked (game re-show
 -- calls the pin swallowed), fresh (first hides; keeps rising on a steady screen = the game rebuilds widgets).
 -- G.nf.on=false (live console) goes back to the old re-hide-every-tick behaviour, for comparisons.
 G.nf=G.nf or {on=true}
 G.nf.cur=G.nf.cur or {reshow={},blocked={},fresh={}}
 G.nf.cum=G.nf.cum or {reshow={},blocked={},fresh={}}
 G.nf.pins=G.nf.pins or setmetatable({},{__mode='k'})
 local function nfInc(kind,tag) tag=tostring(tag or '?') local a,b=G.nf.cur[kind],G.nf.cum[kind] a[tag]=(a[tag] or 0)+1 b[tag]=(b[tag] or 0)+1 end
 G.nfInc=nfInc
 function G.nfPin(w,tag)
  if not w or G.nf.on==false then return false end
  if w._wzmPin then return true end
  return (pcall(function()
   if not w._wzmPinW then
    local base=w.SetAlpha
    if type(base)~='function' then error('no SetAlpha') end
    w.SetAlpha=function(self,a,...) if self._wzmPin then self._wzmPinA=a if a and a~=0 then nfInc('blocked',self._wzmPin) end return base(self,0,...) end return base(self,a,...) end
    local lb=w.setAlpha
    if type(lb)=='function' and lb~=base then
     w.setAlpha=function(self,a,...) if self._wzmPin then self._wzmPinA=a if a and a~=0 then nfInc('blocked',self._wzmPin) end return lb(self,0,...) end return lb(self,a,...) end
    end
    w._wzmPinW=true
   end
   local a=1 pcall(function() a=w:GetAlpha() end)
   w:SetAlpha(0)   -- (not pinned yet: straight through)
   w._wzmPinA=a;w._wzmPin=tag or '?';G.nf.pins[w]=true
  end))
 end
 -- a: the alpha to give back (default: the last one the game asked for, or the one it had when pinned)
 function G.nfUnpin(w,tag,a)
  if not w or not w._wzmPin or (tag and w._wzmPin~=tag) then return end
  w._wzmPin=nil;G.nf.pins[w]=nil
  local v=a if v==nil then v=w._wzmPinA end if v==nil then v=1 end
  pcall(w.SetAlpha,w,v)
 end
 function G.nfUnpinTag(tag) local l={} for w in pairs(G.nf.pins) do if w._wzmPin==tag then l[#l+1]=w end end for _,w in ipairs(l) do G.nfUnpin(w,tag) end end
 function G.nfUnpinAll() local l={} for w in pairs(G.nf.pins) do l[#l+1]=w end for _,w in ipairs(l) do G.nfUnpin(w) end end
 -- hide a game widget (alpha only; input is up to the caller) and keep it hidden
 function G.nfHide(w,tag)
  if not w or not w.GetAlpha then return end
  local ok,a=pcall(w.GetAlpha,w)
  local vis=ok and a and a~=0
  if vis then nfInc(w._wzmNfSeen and 'reshow' or 'fresh',tag) end
  w._wzmNfSeen=true
  if G.nf.on~=false and not w._wzmPin and G.nfPin(w,tag) then return end   -- (the pin takes it to 0 and keeps its alpha)
  if vis then pcall(w.SetAlpha,w,0) end
 end
 -- about every 10 s: log what our ticks still had to re-hide (should stay empty)
 function G.nfReport()
  local nf=G.nf nf.t=(nf.t or 0)+1
  if nf.t%50~=0 then return end
  local function s(t) local p={} for k,v in pairs(t) do p[#p+1]=k..'='..v end table.sort(p) return table.concat(p,',') end
  if next(nf.cur.reshow) then G.log[#G.log+1]='log:noflash re-hidden '..s(nf.cur.reshow)..' | blocked '..s(nf.cur.blocked)..' | fresh '..s(nf.cur.fresh)..(nf.on==false and ' (pin off)' or '') end
  nf.cur={reshow={},blocked={},fresh={}}
 end
 local function hideW(w)
  if not w then return end
  G.nfHide(w,'hub')
  if w._wzmHidden then return end
  w._wzmHidden=true
  for _,f in ipairs({{'SetHandleMouseTree',false},{'SetHandleTouchTree',false},{'SetHandleMouse',false},{'SetFocusable',false}}) do
   if w[f[1]] then pcall(w[f[1]],w,f[2]) end
  end
 end
 function G.hideHub(top)
  local L=top and top.menu and top.menu.MobileMainHubLayout
  if not L then return end
  local P=L.MobilePlayPanel
  if P then hideW(P.MobilePartyWidget);hideW(P.MobilePrivateMatchLobbyButton);hideW(P.MobileMainHubCarousel) end
  -- the tabs themselves stay visible (the navigator moves GEAR UP up into the place of tabs it sees as hidden): only
  -- their contents are hidden, every tick (focus animations can bring them back), and they take no input
  local nav=findId(L.MobileMainHubBottomLeftMenuStack,'tabNavigator')
  if nav then for _,id in ipairs({'tab0','tab1','tab2'}) do local t=findId(nav,id,10)
   if t then
    if not t._wzmNoInput then t._wzmNoInput=true
     for _,f in ipairs({'SetHandleMouseTree','SetHandleTouchTree','SetHandleMouse'}) do if t[f] then pcall(t[f],t,false) end end
     if t.SetFocusable then pcall(t.SetFocusable,t,false) end
    end
    local c=t:getFirstChild() while c do G.nfHide(c,'hubtab') c=c:getNextSibling() end
   end end end
 end
 -- PC-style main menu ([game] menu_style=pc, the default; ADVANCED GRAPHICS > DISPLAY > MAIN MENU STYLE). The mobile
 -- hub's widgets are hidden and a PC-like layout is drawn instead: a tab bar on top (PLAY, WEAPONS, OPERATORS, LAN PLAY,
 -- settings on the right), the play list on the left (mode / map card, LAN PLAY, GEAR UP) and a START MATCH button at
 -- the bottom left; the operator scene stays in the middle. Every button forwards to the hidden original widget, so the
 -- game's own flows (the Lab's local play, SELECT MODE, gear up, settings) run unchanged.
 local ACCENT,DARK,PANEL,GREY=15000660,723466,1579290,10066329
 local function press(w) if w then pcall(function() w:processEvent({name='button_action',controller=0,target=w}) end) end end
 local function hideKeep(w)
  if not w then return end
  if w._wzmA0==nil and not w._wzmPin and w.GetAlpha and w:GetAlpha()~=0 then w._wzmA0=w:GetAlpha() end
  G.nfHide(w,'pchub')
  if not w._wzmNoIn then w._wzmNoIn=true
   for _,f in ipairs({'SetHandleMouseTree','SetHandleTouchTree','SetHandleMouse'}) do if w[f] then pcall(w[f],w,false) end end
   if w.SetFocusable then pcall(w.SetFocusable,w,false) end
  end
 end
 local function colored(e,c) if e and e.SetRGBFromInt then pcall(e.SetRGBFromInt,e,c) end return e end
 -- a flat clickable area (no fill of its own)
 local function hit(parent,id,x,y,w,h,action)
  local e=LUI.UIButton.new();e.id=id;e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
  e:registerEventHandler('button_action',function()action();return true end)
  e:registerEventHandler('button_action_disable',function()action();return true end)
  parent:addElement(e);G.navAdd(parent,id,x,y,w,h,action);return e
 end
 local function pcModeText()
  local lab=rawget(_G,'ProjectWZMLocalCustomization')
  if type(lab)~='table' then return 'SELECT MODE','' end
  local ref=lab.selectedMap or 'mp_mgl_slaughterhouse'
  local mapName,modeName,mp=ref,'',false
  for _,m in ipairs(rawget(_G,'ProjectWZMMPMaps') or {}) do if m.ref==ref then mapName=m.name;mp=true end end
  if mapName=='mp_mgl_nuketown' then mapName='NUKETOWN' mp=true end   -- [season]
  if ref=='mp_mgl_verdansk' then mapName='VERDANSK' elseif ref=='mp_mgl_escape4' then mapName='REBIRTH ISLAND' end
  local bots
  if mp then
   for _,m in ipairs(rawget(_G,'ProjectWZMMPModes') or {}) do if m.ref==lab.mpMode then modeName=m.name end end
   bots=type(lab.botsMP)=='number' and lab.botsMP or 11
  else
   modeName=({[1]='BATTLE ROYALE SOLOS',[2]='BATTLE ROYALE DUOS',[3]='BATTLE ROYALE TRIOS',[4]='BATTLE ROYALE QUADS'})[lab.squadSize or 2] or 'BATTLE ROYALE'
   bots=ref=='mp_mgl_verdansk' and lab.botsVerdansk or lab.botsRebirth
   if type(bots)~='number' then bots=31 end
  end
  return mapName,modeName..'  |  '..bots..(bots==1 and ' BOT' or ' BOTS')
 end
 -- MAP / MODE / BOTS pages of the PC main menu (game-style, offline): they edit the Lab's local-play selection
 -- (ProjectWZMLocalCustomization: selectedMap, mpMode, squadSize, botsMP / botsVerdansk / botsRebirth, botDifficulty,
 -- and for Multiplayer botsAllies / botsOpponents / botDifficultyAllies / botDifficultyOpponents, read by the Lab's
 -- match start in defaultLua.lua). Map pictures are the game's own loading images (MP.GetLobbyMapImage).
 local BRMAPS={{ref='mp_mgl_escape4',name='REBIRTH ISLAND'},{ref='mp_mgl_verdansk',name='VERDANSK'}}
 local MODEDESC={war='Two teams fight it out. First team to the score limit wins.',dom='Capture and hold the three flags to earn points.',
  koth='Capture the hardpoint and hold it while it moves around the map.',conf='Kill enemies and collect their dog tags to score.',
  dm='Everyone for themselves. First to the score limit wins.',sd='Plant or defuse the bomb. One life per round.',
  gun='Every kill gives you the next weapon. First through the list wins.',infect='Killed survivors join the infected. Survive to the end.',
  arena='Two versus two rounds with your own loadout. One life per round.',ctf='Take the enemy flag and bring it home.',
  grind='Collect dog tags and bank them at the drop zones.',hq='Capture the headquarters, then defend it without respawns.',
  control='Attack or defend two zones, with a limited number of lives per team.',
  bitparty='Team Deathmatch with voxel operators. Kills make your head bigger and worth more points.',   -- [bitparty]
  -- [moremodes]
  dd='Attack or defend two bomb sites. You respawn until time runs out.',cyber='Find the EMP and carry it to the enemy data center.',
  grnd='Hold the drop zone to score. Care packages land in it.',oic='One bullet and three lives. A kill gives you the next bullet.',
  havoc='Team Deathmatch with random rule changes.',front='Team Deathmatch with a fixed base for each team.',
  tdef='Hold the flag. Kills count double while your team has it.',tjugg='Each team has a juggernaut. Protect yours, take down theirs.',
  rugby='Take the juggernaut suit and walk it into the enemy end zone.',siege='Domination in rounds. You only respawn when your team captures a flag.',
  ko='Take the bag and hold it. One life per round.',aon='Knives and an empty pistol. Kills earn your perks.',
  bounty='Some players carry a bounty. Taking them down scores extra.',blitz='Run into the enemy goal to score.',
  vip='Bring the VIP to the extraction. One life per round.',assault='Destroy the sites one after the other.',rescue='Bring the prisoner home. One life per round.',
  survival='Hold out against waves of enemy bots. Earn cash, buy gear between waves.'}   -- [survival]
 local DIFF={'RECRUIT','REGULAR','HARDENED','VETERAN','ELITE','REALISTIC'}   -- ELITE (4): Battle Royale only (lab_offline.c / br_director.c sharpen the bots); REALISTIC (5): Multiplayer only, VETERAN for the game plus the human-like layer (defaultLua.lua, hb_* in lab_offline.c / br_director.c)
 local function labSel() local l=rawget(_G,'ProjectWZMLocalCustomization') return type(l)=='table' and l or nil end
 local function isMPMap(ref) for _,m in ipairs(rawget(_G,'ProjectWZMMPMaps') or {}) do if m.ref==ref then return true end end return ref=='mp_mgl_nuketown' and rawget(_G,'ProjectWZMNukeWinter')==true end   -- [season] a host's normal Nuketown, not in our list then
 -- [mapfree] (2026-12-24, Retroid, also in the public version) a menu built after a match shows the map picture out of the map's own zone. Another mood
 -- or another Nuketown makes wzm_android.js close that zone for a fresh load: the card still drew the picture, its memory was locked, crash
 -- (0x1093da8, 0x24ea020). So the bridge calls mapPicsOff first (a plain dark card) and mapPicsOn when the map is there again.
 G.mapPics=setmetatable({},{__mode='k'})
 function G.mapPicSet(e,show)
  local ok=show and pcall(function() e:setImage(RegisterMaterial(MP.GetLobbyMapImage(G.mapPics[e]))) end)
  if not ok then pcall(function() e:setImage(RegisterMaterial('white')) end) end
  pcall(function() e:SetRGBFromInt(ok and 16777215 or 2631720) end)
 end
 function G.mapPicsAll(show) G.mapPicHold=not show local n=0 for e in pairs(G.mapPics) do n=n+1 G.mapPicSet(e,show) end return tostring(n) end
 local function mapImage(parent,ref,x,y,w,h)
  local e=LUI.UIImage.new();e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
  local rm=rawget(_G,'ProjectWZMRealMap') if type(rm)=='function' then ref=(rm(ref)) end   -- [poi] a POI map: its big map's image
  G.mapPics[e]=ref G.mapPicSet(e,not G.mapPicHold)
  local r=(w/h)/(16/9) pcall(function() if r>1.02 then local c=(1-1/r)/2 e:SetVMin(c) e:SetVMax(1-c) elseif r<0.98 then local c=(1-r)/2 e:SetUMin(c) e:SetUMax(1-c) end end)   -- the picture keeps its 16:9 shape, what does not fit is cut off
  parent:addElement(e);return e
 end
 G.mapImage=mapImage
 G.isMPMap=isMPMap
 -- [guestmap] (2026-12-23) the lobby map dvar decides which map's zones the game loads, a guest's too. The host's word sets it about 1 s
 -- after JOIN, and the main menu, built again by the join, wrote the player's OWN map over it: who joined a running match loaded that one
 -- and lost the connection, unless both had picked the same map. So nothing of ours writes it while we are a guest or joining;
 -- what was held back is written once we are on our own again (G.mapTick).
 function G.guestNow()
  local c=type(G.cfg)=='table' and G.cfg or {}
  if tonumber(c.lobby_act)==1 and tonumber(c.lobby_host)==0 then return true end
  if G.lobbyNow and G.lobbyNow.role=='guest' then return true end
  local ago=os.time()-(G.lanJoinAt or 0) return G.lan~=nil and G.lan.joined~=nil and ago>=0 and ago<20
 end
 -- [nkguest] (2026-12-23) Nuketown is Hardhat with another map zone (lab_nk_tick, nkTick), and only the host swapped it: its guests loaded
 -- the real Hardhat and stood outside the map. The map the host has picked, for that watcher; '-' = not known now, or a match runs.
 function G.guestMap()
  local v=G.lobbyView if not v or type(v.map)~='string' or v.map=='' or not (G.lobbyNow and G.lobbyNow.role=='guest') or os.time()-(G.lobbyViewAt or 0)>8 then return '-' end
  local c,m=rawget(_G,'CONDITIONS'),rawget(_G,'ProjectWZMMatchStart') if not c or not c.InGame or c.InGame() or (type(m)=='table' and m.phase~='idle') then return '-' end
  return v.map
 end
 function G.mapPut(ref)
  if G.guestNow() then if not G.mapOwed then G.log[#G.log+1]='log:lobby: a guest: our own map '..tostring(ref)..' is not loaded, the host\'s is' end G.mapOwed=true return false end
  if G.noVd(ref) then G.log[#G.log+1]='log:main menu map: Verdansk is not loaded with the BO6 guns' ref='mp_mgl_escape4' end   -- [bo6vd] the last stop before the game loads it
  G.mapOwed=nil return G.dvStr('#x3ef237da69bb64ef6',ref)
 end
 function G.mapTick(ig)
  if not G.mapOwed or ig or G.guestNow() then return end
  local ms=rawget(_G,'ProjectWZMMatchStart') if type(ms)=='table' and ms.phase~=nil and ms.phase~='idle' then return end
  local lab,rm=labSel(),rawget(_G,'ProjectWZMRealMap') G.mapOwed=nil
  if lab and type(lab.selectedMap)=='string' then G.mapPut(type(rm)=='function' and (rm(lab.selectedMap)) or lab.selectedMap) end
 end
 -- [bo6vd] (2026-12-24) Verdansk and the BO6 files do not fit into the game's fixed pools together (DEV ERROR 5454 17 / 10 while the map
 -- loads, PC and phone): while the BO6 guns are loaded (G.bo6In) Verdansk is not offered, with its areas in multiplayer, and a saved
 -- or left-over choice of it becomes Rebirth Island (multiplayer: the first map) before the menu loads the map.
 function G.noVd(ref)
  if not G.bo6In then return false end   -- set by every tick
  local rm=rawget(_G,'ProjectWZMRealMap') if type(rm)=='function' then ref=(rm(ref)) end return ref=='mp_mgl_verdansk' end
 function G.mapOk(ref) if not G.noVd(ref) then return ref end local m=(rawget(_G,'ProjectWZMMPMaps') or {})[1]
  local to=isMPMap(ref) and m and m.ref or 'mp_mgl_escape4' G.log[#G.log+1]='log:main menu map: '..tostring(ref)..' not with the BO6 guns: '..to return to end
 local function setMap(lab,ref)
  ref=G.mapOk(ref) lab.selectedMap=ref
  if isMPMap(ref) then lab.lastMPMap=ref elseif G.isDMZ() then lab.lastDMZMap=ref else lab.lastBRMap=ref end   -- [section] the map to come back to on each side
  pcall(function() local rm=rawget(_G,'ProjectWZMRealMap') G.mapPut(type(rm)=='function' and (rm(ref)) or ref) end)   -- the frontend preloads the selected map ([poi] the real map)
 end
 G.setMap=setMap
 -- [section] WARZONE / MULTIPLAYER (2026-12-07), as on the console game: picked on a start screen once per game start
 -- (cfg.boot_id, a new id each start; [game] section_boot = the start it was picked in). The main menu, the map picker and
 -- the online / LAN game lists then show only that side. [game] section: 0 not picked yet, 1 Warzone, 2 Multiplayer.
 -- [moremodes] DMZ is a third choice there (Luka 2026-12-17): [game] section 3 = the Warzone side (G.section() 'wz', so maps,
 -- loadouts and lists stay Warzone's) with Rebirth and the BR mode DMZ (lab.brResurgence 21) picked; G.isDMZ() tells it apart.
 function G.section() local v=type(G.cfg)=='table' and tonumber(G.cfg.lab_section) or 0 return ((v==1 or v==3) and 'wz') or (v==2 and 'mp') or nil end
 G.DMZ_MODE=21
 -- [ready] a guest: the host's mode decides
 function G.isDMZ() local v=G.lobbyView if v then return tonumber(v.res)==G.DMZ_MODE and not isMPMap(v.map) end return type(G.cfg)=='table' and tonumber(G.cfg.lab_section)==3 end
 -- (Luka 2026-12-18: "get a solo prototype version on the beta branch that i can show off") DMZ is solo until the lobby part is
 -- tested with two devices: no ONLINE tile, no start with others in the lobby. rawset(_G,'ProjectWZMDmzOnline',true) opens it
 -- DMZ is always trios (Luka 2026-12-17); the Warzone side gets its own squad size back
 function G.dmzTrio()
  local lab=labSel() if not lab or (G.lobbyLab and G.lobbyLab()) then return end
  if G.isDMZ() then if lab.squadSize~=3 then G.wzSquad=lab.squadSize lab.squadSize=3 G.pcLobbySig=nil end
  elseif G.wzSquad then lab.squadSize=G.wzSquad G.wzSquad=nil G.pcLobbySig=nil end
 end
 function G.secName(s) return s=='dmz' and 'DMZ' or (s=='wz' and (G.isDMZ() and 'DMZ' or 'WARZONE')) or (s=='mp' and 'MULTIPLAYER' or '') end
 -- [section] an INTERNET GAMES entry's map: the host sends the map's display name ("HARDHAT", "REBIRTH ISLAND"), an older
 -- host the map ref; G.secMapFits only knew refs, so every multiplayer game counted as Warzone and was listed there
 -- (report 2026-12-08). Names and refs of both lists are matched; an unknown map is listed on both sides.
 function G.secNetFits(map)
  local sc=G.section() map=tostring(map or '') if not sc or map=='' then return true end
  local u=map:upper() local mp
  for _,m in ipairs(rawget(_G,'ProjectWZMMPMaps') or {}) do if m.ref==map or (m.name and tostring(m.name):upper()==u) then mp=true end end
  for _,m in ipairs(BRMAPS) do if m.ref==map or m.name:upper()==u then mp=false end end
  if mp==nil then return true end
  return (sc=='mp')==mp
 end
 function G.secMapFits(ref) local sc=G.section() ref=tostring(ref or '') if not sc or ref=='' then return true end return (sc=='mp')==isMPMap(ref) end
 -- a LAN game's map; a PC host of Verdansk says mp_mgl_verdansk_base (its device tier): the plain name
 function G.mapPlain(ref) return ref and (tostring(ref):gsub('_base$',''):gsub('_high$','')) end
 function G.secInfoMap(info) info=tostring(info or '') return info:match('|wzm|%d+:([^:|]*)') or G.mapPlain(info:match('|mapname|([^|]*)')) end
 -- [section] (2026-12-23, Luka: "warzone, multiplayer and dmz lobby should only be visible in the corresponding gamemode") DMZ
 -- and Resurgence share Rebirth, so the map alone can't tell them apart: a host says its side (wz / mp / dmz) in its
 -- internet list entry (lan:net_host=...|<side>, runtime/wzmnet.c "sec") and in its LAN answer (lan:lobby_sec, \wzv\3.<channel>.<side>).
 -- Games without it (older builds) fall back to the map (DMZ then sees Warzone's).
 function G.secNow() local v=type(G.cfg)=='table' and tonumber(G.cfg.lab_section) or 0 return (v==1 and 'wz') or (v==2 and 'mp') or (v==3 and 'dmz') or nil end
 function G.hostSec() local lab=labSel() if not lab then return nil end if isMPMap(lab.selectedMap) then return 'mp' end if tonumber(lab.brResurgence)==G.DMZ_MODE then return 'dmz' end return 'wz' end
 function G.secLabel(s) return (s=='dmz' and 'DMZ') or (s=='mp' and 'MULTIPLAYER') or (s=='wz' and 'WARZONE') or 'ANOTHER MODE' end
 function G.secFits(s) local c=G.secNow() s=tostring(s or '') if not c or s=='' then return nil end return s==c end   -- nil: not known
 function G.secInfo(info) local s=(tostring(info or ''):match('|wzv|([^|]*)') or ''):match('^%d+%.%a+%.(%a+)$') return (s=='wz' or s=='mp' or s=='dmz') and s or nil end
 -- [channel] (Luka, same message: "beta players should not be able to play with non beta players") the version tag of the
 -- search answers, 4.beta / 4.stable (runtime/lab_offline.c, wzm_android.js [channel]); cfg.lobby_wzv = ours. Another tag, or
 -- none (a build before this one, the stable game today), is hidden and not joined; nothing is checked when ours is unknown.
 -- The words never say "beta" to a stable player (the beta is not announced).
 function G.wzvMine() local v=type(G.cfg)=='table' and G.cfg.lobby_wzv or nil v=v and tostring(v) or '' return v~='' and v or nil end
 function G.wzvBase(v) return v and tostring(v):match('^(%d+%.%a+)') or nil end
 -- [w452] with the BO6 guns installed the channel word ends in the set's letters (4.betaxabcd): split into number, channel, set
 function G.wzvSplit(v)
  local p,w=tostring(v or ''):match('^(%d+)%.(%a+)') if not p then return nil end
  for _,c in ipairs({'beta','stable'}) do if w==c then return p,c,'' end local s=w:match('^'..c..'(x%a%a%a%a)$') if s then return p,c,s end end
  return p,w,''
 end
 function G.wzvWhy(his)
  local mp,mc,ms=G.wzvSplit(G.wzvBase(G.wzvMine())) local hp,hc,hs=G.wzvSplit(his)
  if hp and hp==mp and hc==mc and hs~=ms then
   -- [bo6safe] the second value = what to do about it
   if hs=='' then return 'THIS GAME IS PLAYED WITHOUT THE BO6 GUNS.','SET BO6 GUNS TO OFF TO JOIN.' end
   local c=G.cfg if (tonumber(c.bo6_lost) or 0)>0 or tostring(c.bo6_ops or '')~='' or tonumber(c.bo6_why)==1 then return 'SOME OF YOUR BO6 FILES ARE MISSING OR DAMAGED.','INSTALL THE BO6 GUNS AGAIN, OR ASK THE HOST TO SET BO6 GUNS TO OFF.' end
   if tonumber(c.bo6_none)==1 then return 'THIS GAME IS PLAYED WITH THE BO6 GUNS.','THEY ARE NOT ON PHONES YET. ASK THE HOST TO SET BO6 GUNS TO OFF.' end   -- a phone release without them (make_release.py BO6 not_on)
   if ms=='' then return 'THIS GAME IS PLAYED WITH THE BO6 GUNS.',tostring(c.bo6_set or '')=='' and 'INSTALL THEM, OR ASK THE HOST TO SET BO6 GUNS TO OFF.' or 'YOU HAVE ANOTHER VERSION OF THEM. ASK THE HOST TO SET BO6 GUNS TO OFF.' end
   return 'THIS GAME HAS ANOTHER VERSION OF THE BO6 GUNS.','UPDATE BOTH GAMES, OR BOTH PLAY WITH BO6 GUNS OFF.'
  end
  if hp and hp==mp and hc=='stable' and mc=='beta' then return 'THIS GAME RUNS THE STABLE VERSION, NOT THE BETA.' end
  if not hp or (tonumber(hp) or 0)<(tonumber(mp) or 0) then return 'THIS GAME RUNS AN OLDER VERSION OF THE MOD.' end
  return 'THIS GAME RUNS A DIFFERENT VERSION OF THE MOD.'
 end
 -- [bo6onoff] (Luka 2026-12-23: players with and without the BO6 guns should be able to play together) only the BO6 guns are between us and
 -- that game, and ours can be switched: 0 = OFF gets us in, 1 = ON does (the same set is installed here), nil = neither
 function G.bo6Can(his)
  local set=type(G.cfg)=='table' and tostring(G.cfg.bo6_set or '') or '' if set=='' then return nil end
  local mp,mc,ms=G.wzvSplit(G.wzvBase(G.wzvMine())) local hp,hc,hs=G.wzvSplit(his)
  if not mp or hp~=mp or hc~=mc or hs==ms then return nil end
  if hs=='' then return 0 end if ms=='' and hs==set then return 1 end return nil end
 -- [bo6safe] only the BO6 guns are between us and that game: it is listed, JOIN says what to do (a hidden game of a friend explains nothing)
 function G.bo6Only(his) local mp,mc,ms=G.wzvSplit(G.wzvBase(G.wzvMine())) local hp,hc,hs=G.wzvSplit(his) return mp~=nil and hp==mp and hc==mc and hs~=ms end
 -- [bo6safe] off by themselves: two starts in a row ended while the guns loaded. Switched on by hand (the question, the settings page) forgets them.
 function G.bo6Held() local c=G.cfg return type(c)=='table' and tonumber(c.bo6_why)==2 and tonumber(c.bo6_on)~=1 end
 function G.bo6Retry() if G.bo6Held() then G.cfg.bo6_why=0 G.bo6Seen=0 end G.pending[#G.pending+1]='w452:retry' end
 function G.bo6Restart(v)   -- switches the guns and starts the game again (or says that the player has to)
  if v==1 then G.bo6Retry() end
  G.cfg.bo6_guns=v G.bo6Seen=v G.pending[#G.pending+1]='set:bo6_guns='..v
  G.log[#G.log+1]='log:BO6 guns '..(v==1 and 'on' or 'off')..' from the next start'
  if tonumber(G.cfg.can_restart)==1 then G.pending[#G.pending+1]='app:restart' return end
  G.lobbyDlgShow({title='BO6 GUNS '..(v==1 and 'ON' or 'OFF'),why='CLOSE THE GAME AND START IT AGAIN.',sub='IT CHANGES WITH THE NEXT START.',t=os.time()}) end
 function G.bo6Ask(v,title,why,sub)
  local can=tonumber(G.cfg.can_restart)==1
  return G.lobbyDlgShow({title=title,why=why,sub=sub or (v==1 and 'YOUR CLASSES WITH BO6 GUNS COME BACK.' or 'YOUR CLASSES WITH BO6 GUNS ARE KEPT AND COME BACK WITH ON.'),t=os.time(),
   act={label=(v==1 and 'TURN ON' or 'TURN OFF')..(can and ' + RESTART' or ''),go=function() G.bo6Restart(v) end}}) end
 -- [bo6again] once all gun files are in, the front-end map starts again once (w452_zones.inc lab_w452_again_frame): that would close a lobby or a
 -- start of a match. cfg.bo6_again: 1 = it is still to come, JOIN / HOST / START MATCH wait and say so; 2 = the same, but nobody waits any
 -- longer (90 s on the main menu); 0 = over. Whoever gets into a lobby or a match before it switches it off (w452:noagain): after the match
 -- the front end starts anyway.
 G.BO6W='LOADING BO6 GUNS, ONE MOMENT...'
 function G.bo6Wait(what)
  if G.bo6Again==1 then if not G.bo6WaitTold then G.bo6WaitTold=true G.log[#G.log+1]='log:'..what..' waits for the BO6 guns' end return true end
  if G.bo6Again==2 then G.bo6NoAgain(what) end return false end
 function G.bo6NoAgain(what)
  if G.bo6Skip then return end G.bo6Skip=true G.pending[#G.pending+1]='w452:noagain' G.log[#G.log+1]='log:BO6 guns: '..what..' comes before the second start of the menu, that one is left out' end
 function G.bo6Busy()   -- a lobby or a starting match
  local ms=rawget(_G,'ProjectWZMMatchStart') local ph=type(ms)=='table' and ms.phase or 'idle' local r=G.lobbyNow and G.lobbyNow.role
  return (G.sc or ph~='idle' or (G.lan and G.lan.hosting) or r=='host' or r=='guest') and true or false end
 local function bo6AgainTick(cfg)
  local n=tonumber(cfg.bo6_again) or 0 local was=G.bo6Again G.bo6Again=n
  if n>0 and not G.bo6Skip then
   if G.bo6Busy() then G.bo6NoAgain('a lobby or a match') end
  end
  if was==1 and n~=1 then   -- the buttons are back: the text goes
   if G.lan and G.lan.status==G.BO6W then G.lan.status=nil if G.lanRefresh then G.lanRefresh() end end
   if G.la and G.la.status==G.BO6W then G.la.status=nil if G.laRoot and G.la.menu then G.laOpen(G.la.menu) end end
  end
 end
 function G.bo6Tick(cfg,name)   -- BO6 GUNS was changed on the settings page: restart now or later
  if type(cfg)~='table' then return end
  bo6AgainTick(cfg)
  -- [bo6safe] once per start: guns are left out (their files), or all of them are off (shared files, or two starts that ended while they loaded)
  local n,w=tonumber(cfg.bo6_lost) or 0,tonumber(cfg.bo6_why) or 0 local _,m=tostring(cfg.bo6_ops or ''):gsub('[^|]+','') local all=n+m
  -- [bo6again] the menu starts again in a moment: a message now would be gone with it. The start screen (WARZONE / MULTIPLAYER / DMZ) or another
  -- page lies over the main menu: after it
  local hold=tonumber(cfg.bo6_again)==1 or G.playOverlay~=nil or G.lanOverlay~=nil or G.laRoot~=nil or G.opRoot~=nil or G.loRoot~=nil or G.bkRoot~=nil or G.lnRoot~=nil
  if (all>0 or w>0) and not hold and tonumber(cfg.bo6_told)~=1 and not G.bo6Told and not G.overlay and name=='MainMenuMobile' and not G.lobbyDlg then
   local ok if w==2 then ok=G.bo6Ask(1,'BO6 GUNS ARE OFF','THE GAME STOPPED TWICE WHILE IT LOADED THEM.','YOU CAN PLAY WITHOUT THEM. IF IT HAPPENS AGAIN, INSTALL THE BO6 GUNS AGAIN.')
   else ok=G.lobbyDlgShow({title=w==1 and 'BO6 GUNS ARE OFF' or (n>0 and n..' BO6 GUN'..(n>1 and 'S' or '') or '')..(n>0 and m>0 and ' AND ' or '')..(m>0 and m..(n>0 and ' OPERATOR' or ' BO6 OPERATOR')..(m>1 and 'S' or '') or '')..(all==1 and ' IS LEFT OUT' or ' ARE LEFT OUT'),why=(w==1 or all>1) and 'THEIR FILES ARE MISSING OR DAMAGED.' or 'ITS FILE IS MISSING OR DAMAGED.',sub='INSTALL THE BO6 GUNS AGAIN TO GET THEM BACK. YOUR CLASSES ARE KEPT.',notice=true,secs=20,t=os.time()}) end
   -- said = closed or answered (G.lobbyDlgClose): at the start the engine restarts its menus once, and the first dialog is gone unread (2026-12-24)
   if ok then G.bo6Told=true if G.lobbyDlg then G.lobbyDlg.done=function() G.pending[#G.pending+1]='w452:told' end end end return
  end
  if tostring(cfg.bo6_set or '')=='' then return end
  local v,on=tonumber(cfg.bo6_next),tonumber(cfg.bo6_on) if G.bo6Seen==nil then G.bo6Seen=v end
  if hold or G.bo6Seen==v or G.overlay or name~='MainMenuMobile' or G.lobbyDlg then return end
  G.bo6Seen=v if v~=on then G.bo6Ask(v,'BO6 GUNS '..(v==1 and 'ON' or 'OFF'),'THIS NEEDS A RESTART OF THE GAME.') end end
 function G.wzvFits(info)
  local mine=G.wzvBase(G.wzvMine()) if not mine then return true end
  local his=G.wzvBase(tostring(info or ''):match('|wzv|([^|]*)')) if his==mine then return true end
  return false,G.wzvWhy(his)   -- and what to do, for the BO6 guns
 end
 -- [modeleft] a guest's own sub-mode and loot tables must be the host's (DEV ERROR 6144 / 5819): the BR sub-mode for a map and mode
 function G.lobbySub(map,res)
  local mp=G.isMPMapG(map) if mp then return '' end res=tonumber(res) or 1
  local want=(rawget(_G,res~=0 and 'ProjectWZMBRResurgence' or 'ProjectWZMBRClassic') or {})[map] or ''   -- classic Verdansk: the host runs "aladdin" (defaultLua brSubMode)
  if res==3 and map=='mp_mgl_escape4' then want='zxp' end   -- [zxp] Zombie Royale host
  local hm for _,m in ipairs(rawget(_G,'ProjectWZMBRModes') or {}) do if m.id==res then hm=m end end   -- [moremodes] the host's mode
  if hm then want=hm.sub or (hm.res and want or '') end
  return want,hm
 end
 -- [havoc] a guest's bar with the modifiers asks the Havoc switch of its own game (CONDITIONS.IsMagellanBRHavocEnabled), which only a host's
 -- start sets; a switch left on by our own last match goes off the same way
 function G.lobbyHavoc(map,res) local on=tonumber(res)==4 and map=='mp_mgl_escape4' if on~=G.lobbyHavocSet then G.lobbyHavocSet=on G.pending[#G.pending+1]='havoc:'..(on and 1 or 0) end end
 -- a join: what our own last match left goes at once. In a lobby the host's settings follow (G.lobbyTick); a running match never sends them
 -- before it loads, so this is all it gets: the side from its version tag, the map from the list, Resurgence for a Warzone match.
 function G.joinMode(info)
  info=tostring(info or '') local p=G.lobbyParse(info:match('|wzm|([^|]*)') or '') local side=G.secInfo(info) local want
  if p then want=G.lobbySub(p.map,p.res)
  elseif side=='mp' then want=''
  elseif side=='dmz' then want='dmz'
  elseif side=='wz' then want=G.lobbySub(G.mapPlain(info:match('|mapname|([^|]*)')) or '',1) end
  if not want then return end
  local ok=G.dvStr('#x37611a2790a0bf7fe',want) G.lobbySubSet=nil G.lobbyLootSet=nil G.lobbyHavocSet=nil G.lobbyHavoc(p and p.map,p and p.res)
  G.log[#G.log+1]='log:lobby: joining: br sub-mode '..(want=='' and '(none)' or want)..(ok and '' or ' (dvar setter missing)')
 end
 function G.joinNo(info)   -- [rejoin] a found game that can't take us now: the reason and what to do, or nil
  info=tostring(info or '') if info:match('|islobby|(%d+)')~='0' then return nil end
  if G.secInfo(info)=='dmz' then return 'THIS RAID HAS ALREADY STARTED.','JOIN AGAIN WHEN THE HOST IS BACK IN THE LOBBY.' end
  local n,m=tonumber(info:match('|clients|(%d+)')),tonumber(info:match('|maxclients|(%d+)'))
  if n and m and m>0 and n>=m then return 'THIS MATCH IS FULL.','TRY AGAIN LATER.' end
 end
 function G.lanFits(info)   -- a found LAN game: true, or false and 'version' / 'side'
  if not G.wzvFits(info) and not G.bo6Only(G.wzvBase(tostring(info or ''):match('|wzv|([^|]*)'))) then return false,'version' end   -- [bo6onoff] listed, JOIN offers the switch or says what is missing
  local f=G.secFits(G.secInfo(info)) if f==nil then f=G.secMapFits(G.secInfoMap(info)) end
  if not f then return false,'side' end return true
 end
 function G.dmzMap(ref) return ref=='mp_mgl_escape4' or (ref=='mp_mgl_verdansk' and not G.android) end   -- the maps DMZ is offered on: Verdansk has no exits, stash or grunts on Android (wzm_android.js, DMZ exfil)
 -- [lastpick] (2026-12-23) the menu's choices: map, squad size and mode, for Warzone, Multiplayer and DMZ each. The table that holds
 -- them is new with every Lua state (after a match, at start); phones came back to HARDHAT / Rebirth and DUOS, the PC to DUOS and Team
 -- Deathmatch. Saved as [game] last_* (gfx_settings.c). pickBack: once per table; a saved map or mode that is not offered any more is
 -- skipped, so the usual first choice stays. pickKeep: every tick, what is chosen now. Never with a host's values (G.lobbyLab).
 function G.pickSide(lab) return isMPMap(lab.selectedMap) and 'mp' or (tonumber(lab.brResurgence)==G.DMZ_MODE and 'dmz') or 'wz' end
 function G.pickBack(lab,cfg)
  local function s(k) local v=cfg[k] return type(v)=='string' and v~='' and G.mapOk(v) or nil end   -- [bo6vd]
  local function mp(v) if v=='mp_mgl_nuketown' and rawget(_G,'ProjectWZMNukeWinter') then v='mp_mgl_nuketown_winter' end
   for _,m in ipairs(rawget(_G,'ProjectWZMMPMaps') or {}) do if m.ref==v then return v end end
   if v=='mp_mgl_nuketown_winter' then return mp('mp_mgl_nuketown') end end   -- the winter edition is not offered any more: the normal one
  local function br(v) return (v=='mp_mgl_verdansk' or v=='mp_mgl_escape4') and v or nil end
  local dz=s('last_dmz_map') lab.lastBRMap=br(s('last_wz_map')) or lab.lastBRMap lab.lastMPMap=mp(s('last_mp_map')) or lab.lastMPMap
  lab.lastDMZMap=G.dmzMap(dz) and dz or lab.lastDMZMap
  local sc,to=G.secNow() if sc=='wz' then to=lab.lastBRMap elseif sc=='mp' then to=lab.lastMPMap elseif sc=='dmz' then to=lab.lastDMZMap end
  if not to then local lm=s('last_map') to=br(lm) or mp(lm) end   -- settings from before (PC): the one map saved then
  if to and to~=lab.selectedMap then lab.selectedMap=to G.log[#G.log+1]='log:main menu map: '..to..' (chosen last time)' end
  local wm=tonumber(cfg.last_wz_mode) if wm and wm>=0 and wm~=G.DMZ_MODE then lab.wzMode=wm end
  local sq=tonumber(cfg.last_squad) if sq and sq>=1 and sq<=4 then if sc=='dmz' then G.wzSquad=sq lab.squadSize=3 else lab.squadSize=sq end end
  local mm,okf=s('last_mp_mode'),rawget(_G,'ProjectWZMModeOK')
  if mm then for _,m in ipairs(rawget(_G,'ProjectWZMMPModes') or {}) do
   if m.ref==mm and (type(okf)~='function' or okf(lab.lastMPMap or lab.selectedMap,mm)) then lab.mpMode=mm end end end
 end
 function G.pickKeep(lab,cfg)
  local function put(k,v) if v~=nil and v~=G['saved_'..k] and v~=cfg[k] then G.pending[#G.pending+1]='set:'..k..'='..v end if v~=nil then G['saved_'..k]=v end end
  local m=lab.selectedMap if type(m)~='string' then return end
  local sc=G.pickSide(lab) if sc~=G.secNow() then return end   -- the start screen is open, or the side changes just now
  if sc=='mp' then lab.lastMPMap=m put('last_mp_map',m) if type(lab.mpMode)=='string' then put('last_mp_mode',lab.mpMode) end
  elseif sc=='dmz' then lab.lastDMZMap=m put('last_dmz_map',m)
  else lab.lastBRMap=m put('last_wz_map',m) lab.wzMode=tonumber(lab.brResurgence) put('last_wz_mode',lab.wzMode) put('last_squad',tonumber(lab.squadSize)) end
 end
 function G.secSet(sc)
  local v=sc=='wz' and 1 or (sc=='dmz' and 3 or 2)
  if type(G.cfg)~='table' then G.cfg={} end
  G.cfg.lab_section=v;G.pending[#G.pending+1]='set:lab_section='..v
  local b=tonumber(G.cfg.boot_id) if b then G.cfg.lab_section_boot=b;G.pending[#G.pending+1]='set:lab_section_boot='..b end
  local lab=labSel()
  if lab and not (G.lobbyLab and G.lobbyLab()) then
   local dz=tonumber(lab.brResurgence)==G.DMZ_MODE   -- [lastpick] DMZ and Warzone keep a map and a mode of their own
   if sc=='wz' and (isMPMap(lab.selectedMap) or (dz and lab.lastBRMap)) then setMap(lab,lab.lastBRMap or 'mp_mgl_escape4')
   elseif sc=='mp' and not isMPMap(lab.selectedMap) then local m=(rawget(_G,'ProjectWZMMPMaps') or {})[1] setMap(lab,lab.lastMPMap or (m and m.ref) or lab.selectedMap) end
   if sc=='dmz' then local to=G.dmzMap(lab.lastDMZMap) and lab.lastDMZMap or (G.dmzMap(lab.selectedMap) and lab.selectedMap) or 'mp_mgl_escape4'
    if not dz then lab.wzMode=tonumber(lab.brResurgence) end
    if to~=lab.selectedMap then setMap(lab,to) end lab.brResurgence=G.DMZ_MODE   -- DMZ: Rebirth or Verdansk (Luka 2026-12-21)
   elseif sc=='wz' and dz then lab.brResurgence=lab.wzMode or 1 end   -- back to Warzone's own mode, or Resurgence
   if sc~='mp' and lab.squadSize~=1 and lab.squadSize~=2 and lab.squadSize~=3 and lab.squadSize~=4 then lab.squadSize=2 end
   pcall(G.dmzTrio)
  end
  G.log[#G.log+1]='log:section: '..(sc=='dmz' and 'DMZ' or G.secName(sc))
  if G.sideScene then pcall(G.sideScene) end   -- the main menu shows this side's operator (stats group 6 / 3)
  G.pcLobbySig=nil   -- the LOBBY list redraws (no SPECGRU / KORTAC tags on the WARZONE side)
 end
 local function teamBots(lab)
  local a,o=tonumber(lab.botsAllies),tonumber(lab.botsOpponents)
  if not a or not o then local b=type(lab.botsMP)=='number' and lab.botsMP or 11;a=math.floor(b/2);o=b-a end
  return a,o
 end
 -- Match rules for multiplayer modes (RULES page): engine MatchRules "commonOption" fields, saved as [rules] in the ini
 -- (gfx keys rule_*, -1 = the mode's own value). defaultLua.lua writes ProjectWZMLocalCustomization.rules into the
 -- rules right after the mode has loaded its defaults, before the match starts.
 local function mins(v) return v==0 and 'NONE' or (v<60 and v..' S' or math.floor(v/60)..' MIN') end
 local function offon(v) return v==1 and 'ON' or 'OFF' end
 G.RULES={
  {key='rule_time',field='timeLimit',label='TIME LIMIT',vals={60,120,180,300,600,900,1200,1800,0},fmt=mins},
  {key='rule_score',field='scoreLimit',label='SCORE LIMIT',vals={5,10,25,50,75,100,150,200,300,0},fmt=function(v) return v==0 and 'NONE' or tostring(v) end},
  {key='rule_wins',field='winLimit',label='ROUNDS TO WIN',vals={1,2,3,4,5,6,8,10}},
  {key='rule_lives',field='numLives',label='LIVES',vals={1,2,3,5,10,0},fmt=function(v) return v==0 and 'UNLIMITED' or tostring(v) end},
  {key='rule_health',field='maxHealth',label='MAX HEALTH',vals={30,50,100,150,200,250,300,500,1000}},
  {key='rule_respawn',field='respawnDelay',label='RESPAWN DELAY',vals={0,1,2,3,5,10},fmt=function(v) return v..' S' end},
  {key='rule_ff',field='friendlyFire',label='FRIENDLY FIRE',vals={0,1,2,3},fmt=function(v) return ({'OFF','ON','REFLECT','SHARED'})[v+1] end},
  {key='rule_hardcore',field='hardcoreModeOn',label='HARDCORE',vals={0,1},fmt=offon,bool=true},
  {key='rule_headshots',field='headshotsOnly',label='HEADSHOTS ONLY',vals={0,1},fmt=offon,bool=true},
  {key='rule_killstreaks',field='allowKillstreaks',label='KILLSTREAKS',vals={1,0},fmt=offon,bool=true},
  {key='rule_perks',field='allowPerks',label='PERKS',vals={1,0},fmt=offon,bool=true},
  {key='rule_killcam',field='showKillcam',label='KILLCAM',vals={1,0},fmt=offon,bool=true},
  {key='rule_radar',field='radarAlwaysOn',label='RADAR ALWAYS ON',vals={0,1},fmt=offon},
  -- [omni] not an engine rule (own): the port applies it (runtime/omni.inc), in Battle Royale too. Keep new rules at the
  -- end: the lobby sends the values in this order.
  {key='rule_movement',own=true,label='MOVEMENT RULE SET',vals={1},fmt=function() return 'OMNIMOVEMENT' end},
  -- [tpp] the game's own third-person mode, switched by runtime/tpp.inc (Android: tppTick in wzm_android.js)
  {key='rule_tpp',own=true,label='PERSPECTIVE',vals={1},fmt=function() return 'THIRD PERSON' end},
 }
 -- the RULES page's order: the port's own rules (movement, perspective) first; Battle Royale has only those
 function G.rulesPage(mp)
  local t={} for _,r in ipairs(G.RULES) do if r.own then t[#t+1]=r end end   -- [omni]
  if mp then for _,r in ipairs(G.RULES) do if not r.own then t[#t+1]=r end end end
  return t
 end
 -- a rule of the port (own: movement, perspective) is on with 1 only; a 0 in the settings file is off like no value (the row said OMNIMOVEMENT for it)
 local function ruleOn(r,v) return (v and v>=0 and not (r.own and v==0)) and v or nil end
 function G.ruleValue(r) return ruleOn(r,type(G.cfg)=='table' and tonumber(G.cfg[r.key]) or nil) end
 -- the table defaultLua.lua applies: field -> value (booleans as true / false)
 function G.rulesTable()
  local t={};local n=0
  for _,r in ipairs(G.RULES) do local v=not r.own and G.ruleValue(r) if v then n=n+1;if r.bool then t[r.field]=(v==1) else t[r.field]=v end end end
  return t,n
 end
 function G.rulesSummary()
  local parts={}
  for _,r in ipairs(G.RULES) do local v=(G.ruleShown or G.ruleValue)(r)   -- [lobby] a guest: the host's
   if v then parts[#parts+1]=(r.own and r.fmt(v)) or (r.key=='rule_time' and mins(v)) or (r.key=='rule_score' and ('SCORE '..(v==0 and 'NONE' or v))) or (r.key=='rule_health' and (v..' HP')) or (r.fmt and (r.label..' '..r.fmt(v))) or (r.label..' '..v) end end
  if #parts==0 then return 'GAME DEFAULTS' end
  local s=table.concat(parts,', ');if #s>40 then s=#parts..' CHANGED: '..s end
  return #s>44 and (s:sub(1,42)..'..') or s
 end
 function G.ruleSet(r,v)
  if type(G.cfg)~='table' then G.cfg={} end
  G.cfg[r.key]=v;G.pending[#G.pending+1]='set:'..r.key..'='..v
 end
 -- ===== [ui2] the new menu look (Luka 2026-12-19: "clean up the menus", "Build all of the new menus inside the game"): one
 -- top bar, flat cards, click = select, what it is and its buttons in a panel on the right. Units: 1920 x 1080, 0/0 = centre.
 G.UC={bg=658188,top=855824,line=2764079,card=1447962,btn=2303529,wh=16777215,gr=9343636,dim=7633018,ye=15000660,gn=6537319,rd=15687509,bl=7123199}
 function G.ut(p,v,x,y,w,h,size,al,c)   -- text; al 'l' / 'c' / 'r'
  local e=text(p,tostring(v or ''),x,y,w,h,size,al~='c') if al=='r' then pcall(e.SetAlignment,e,LUI.Alignment.Right) end
  if c then pcall(e.SetRGBFromInt,e,c) end return e end
 function G.uimg(p,m,x,y,w,h,a) if type(m)~='string' or m=='' or m=='none' then return end
  local e=LUI.UIImage.new() e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
  if pcall(function() e:setImage(RegisterMaterial(m)) end) then if a then e:SetAlpha(a) end p:addElement(e) return e end end
 function G.uhit(p,id,x,y,w,h,act)
  local e=LUI.UIButton.new();e.id=id;e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
  e:registerEventHandler('button_action',function()act();return true end) e:registerEventHandler('button_action_disable',function()act();return true end)
  p:addElement(e);G.navAdd(p,id,x,y,w,h,act);return e end
 function G.ubox(p,x,y,w,h,c,t) rect(p,x,y,w,t,c,1) rect(p,x,y+h-t,w,t,c,1) rect(p,x,y,t,h,c,1) rect(p,x+w-t,y,t,h,c,1) end   -- the outline of what is selected
 function G.ubtn(p,id,label,x,y,w,h,yellow,act,size)
  rect(p,x,y,w,h,yellow and G.UC.ye or G.UC.btn,1) size=size or 25
  G.ut(p,label,x,y+(h-size*1.25)/2,w,size*1.25,size,'c',yellow and 723466 or G.UC.wh)
  if act then G.uhit(p,id,x,y,w,h,act) end end
 function G.uhead(p,t,x,y,w,right,rc) G.ut(p,t,x,y,w,26,23,'l',G.UC.wh) if right then G.ut(p,right,x,y+3,w,23,20,'r',rc or G.UC.gr) end end
 function G.ucut(t,n) if #t>n then t=(t:sub(1,n-1):gsub('%s+$',''))..'.' end return t end
 function G.urow(p,a,b,x,y,w,c) G.ut(p,a,x,y+10,w,26,21,'l',G.UC.gr) G.ut(p,b,x,y+10,w,26,21,'r',c or G.UC.wh) rect(p,x,y+46,w,1,G.UC.line,1) return y+47 end
 -- the bar: title (a click goes back when there is somewhere to go), tabs {label, action}, returns where the tabs end
 G.urect=rect
 function G.ubar(p,title,back,tabs,cur)
  local n9=#(tabs or {})>7   -- [dmztabs] the DMZ bar: nine tabs from just behind the title
  local C=G.UC rect(p,-1600,-540,3200,84,C.top,1) rect(p,-1600,-456,3200,4,C.ye,1)   -- the yellow stripe (Luka 2026-12-19: "bring back that yellow stripe at the top")
 
  if back then G.ut(p,'<',-904,-515,30,34,28,'l',C.ye) G.ut(p,title,-874,-515,262,34,28,'l',C.wh) G.uhit(p,'WZMUiBack',-930,-536,n9 and 180 or 310,78,back)
  else G.ut(p,'WZM',-904,-515,80,34,28,'l',C.wh) G.ut(p,title,-838,-515,230,34,28,'l',C.ye) end
  local cp=#(tabs or {})>6   -- [dmzop] seven DMZ tabs: smaller, so the resources still fit on the right
  local x=n9 and -740 or -604 for i,t in ipairs(tabs or {}) do local w=cp and 22+#t[1]*13 or 30+#t[1]*15
   G.ut(p,t[1],x,cp and -512 or -514,w,34,cp and 22 or 26,'c',i==cur and C.wh or C.gr) if i==cur then rect(p,x+8,-464,w-16,9,C.ye,1) end
   if t[2] then G.uhit(p,'WZMUiTab'..i,x,-536,w,78,t[2]) end x=x+w+(cp and 10 or 14) end
  return x
 end
 -- rows {h=height, draw=function(y)} between y0 and y1, scrolled by whole rows (G.uTop[key]); wheel, finger and controller
 G.uTop={}
 function G.uscroll(p,key,rows,x,w,y0,y1,redraw)
  local n=#rows local function ends(top) local y=y0 for i=top,n do y=y+rows[i].h if y>y1+14 then return i-1 end end return n end
  local hi=1 while hi<n and ends(hi)<n do hi=hi+1 end
  local top=math.max(1,math.min(hi,G.uTop[key] or 1)) G.uTop[key]=top
  local last=ends(top) local y=y0 for i=top,last do rows[i].draw(y) y=y+rows[i].h end
  if hi>1 then rect(p,x+w+10,y0,4,y1-y0,G.UC.card,1) rect(p,x+w+10,y0+(y1-y0)*(top-1)/n,4,(y1-y0)*(last-top+1)/n,G.UC.dim,1) end
  G.uScr={key=key,hi=hi,y0=y0,y1=y1,x=x,w=w,go=function(d) local t=math.max(1,math.min(hi,(G.uTop[key] or 1)+d)) if t~=G.uTop[key] then G.uTop[key]=t redraw() return true end end}
  if hi>1 then G.tsAdd(p,x,y0,w,y1-y0,(y1-y0)/math.max(1,last-top+1),false,function(d) G.uScr.go(d) end) end
 end
 -- a gun's picture: by weapon, or by the name it shows (the stash knows only the name)
 function G.wpic(ref) if type(ref)~='string' or ref=='' or ref=='none' then return end
  local key='wImg_'..ref local m=G[key] if m==nil then
   local function pic(f) local ok,r=pcall(f,ref) if ok and type(r)=='string' and r~='' and r~='white' and r~='ui_shared_transparent' then return r end end
   m=pic(WEAPON.GetProgressionImage) or pic(WEAPON.GetImage) or false G[key]=m end
  return m or nil end
 function G.wsPic(ws)
  local ref,id pcall(function() ref=ws.weapon:get() id=tonumber(ws.lootItemID:get()) end)
  if type(ref)~='string' or ref=='' or ref=='none' then return end
  if id and id>0 then local key='wImgId_'..ref..id local m=G[key] if m==nil then m=false
    if G.bcFind(G.bcBps(ref),id) then local ok,r=pcall(WEAPON.GetLootVariantImageByID,id)
     if ok and type(r)=='string' and r~='' and r~='white' and r~='ui_shared_transparent' and not r:find('xhash',1,true) and r:sub(1,1)~='@' then m=r end end
    G[key]=m end
   if m then return m end end
  return G.wpic(ref) end
 -- the name of the gun in a weapon setup; some blueprints have none and show their internal one (JUP_JP19_AR_...): the gun's then
 function G.wsName(ws) local n='' pcall(function() n=string.upper((tostring(WEAPON.GetWeaponNameFromWeaponSetup(ws) or ''):gsub('%^%d',''):gsub('%c',''))) end)
  if n=='' or n:find('_',1,true) or n:find('XHASH',1,true) then pcall(function() local l=LocalizeString(WEAPON.GetName(ws.weapon:get())) if type(l)=='string' and l~='' and not l:find('xhash',1,true) and not l:find('_',1,true) then n=string.upper(l) end end) end
  if n=='' or n:find('_',1,true) or n:find('XHASH',1,true) then pcall(function() local r=ws.weapon:get() for _,w in ipairs(G.wListAll and G.wListAll() or {}) do if w.ref==r then n=string.upper(w.name) end end end) end   -- the list's own name
  return (n:gsub('^%s+',''):gsub('%s+$','')) end
 function G.wpicName(n)
  if not G.wNames then local t={} local any=false
   for _,w in ipairs(G.wListAll and G.wListAll() or {}) do t[(tostring(w.name):upper():gsub('[^%w]',''))]=w.ref any=true end
   if any then G.wNames=t else return end
   pcall(function() if type(WEAPON.allLootMods)~='table' or next(WEAPON.allLootMods)==nil then pcall(WEAPON.PopulateLootMods) end
    for w,l in pairs(WEAPON.allLootMods) do for _,m in ipairs(type(l)=='table' and l or {}) do pcall(function() local id=tonumber(m.weaponData.lootID) local k=id and tostring(WEAPON.GetLootWeaponName(0,id) or ''):upper():gsub('[^%w]','') if k and k~='' and not t[k] then t[k]=w end end) end end end) end
  return G.wpic(G.wNames[(tostring(n):upper():gsub('[^%w]',''))]) end
 function G.uline(p,x1,y1,x2,y2,c)   -- a thin line between two points
  local dx,dy=x2-x1,y2-y1 local len=math.sqrt(dx*dx+dy*dy) local mx,my=(x1+x2)/2,(y1+y2)/2
  local e=rect(p,mx-len/2,my-1,len,2,c,0.8) pcall(e.SetZRotation,e,-math.deg((math.atan2 or math.atan)(dy,dx))) return e end
 -- where every gun stands on the gunsmith page (measured in the game, 2026-12-19: 1920 x 1080 units from the middle):
 -- ref, left, top, right, bottom, height of the muzzle, height of the stock, magazine (percent of the length), top edge at the sight, lower edge of the handguard
 G.GSBOX=[[
iw9_ar_acharlie300 -513 -79 419 236 -22 6 39 -62 0;iw9_ar_akilo -659 -73 497 242 -22 34 44 -56 -11;iw9_ar_akilo105 -569 -73 435 242 -34 39 41 -56 22;
iw9_ar_akilo74 -491 -79 368 248 -28 22 32 -56 236;iw9_ar_augolf -430 -96 352 225 -34 28 61 -45 163;iw9_ar_fecho -486 -107 407 214 -17 -17 68 -96 22;
iw9_ar_golf3 -575 -84 541 180 -34 39 45 -45 -17;iw9_ar_helima -497 -79 329 264 -17 28 66 -56 6;iw9_ar_kilo53 -536 -73 419 214 -34 39 37 -62 17;
iw9_ar_malima -491 -124 385 242 -11 34 59 -73 17;iw9_ar_mcbravo -480 -62 301 236 -22 22 44 -39 6;iw9_ar_mcharlie -502 -73 357 248 -28 22 41 -51 11;
iw9_ar_mike16 -553 -101 553 236 -28 22 48 -90 -11;iw9_ar_mike4 -530 -79 396 236 -22 28 46 -34 0;iw9_ar_ralpha -491 -73 329 248 -22 22 33 -51 225;
iw9_ar_scharlie -536 -90 441 248 -17 34 45 -68 11;iw9_ar_schotel -486 -118 452 197 -17 34 47 -56 0;iw9_br_msecho -547 -84 435 225 -45 39 42 -45 17;
iw9_br_ngsierra -497 -112 413 202 -22 6 74 -84 17;iw9_br_soscar14 -642 -56 547 225 0 84 46 -39 -6;iw9_dm_crossbow -491 -56 441 180 -11 39 62 -51 107;
iw9_dm_la700 -363 -84 463 129 6 62 82 -79 39;iw9_dm_mike14 -592 -39 458 169 -17 51 78 -34 34;iw9_dm_mike24 -424 -39 441 141 6 73 92 -28 34;
iw9_dm_pgolf1 -424 -56 513 163 -17 39 65 -45 6;iw9_dm_sa700 -530 -39 441 169 -11 56 67 -34 22;iw9_dm_sbeta -486 -34 430 158 -11 84 91 -34 11;
iw9_dm_scromeo -480 -62 430 146 -11 11 52 -39 -6;iw9_dm_stango25 -424 -45 419 158 -11 17 54 -34 17;iw9_dm_xmike2010 -385 -96 486 141 -17 28 69 -79 11;
iw9_lm_ahotel -530 -73 385 186 -6 39 71 -45 -6;iw9_lm_foxtrot -424 -56 307 152 -17 22 50 -39 0;iw9_lm_kilo21 -508 -56 402 174 -28 39 42 -45 0;
iw9_lm_ngolf7 -480 -68 441 231 -11 51 40 -39 28;iw9_lm_rkilo -586 -56 441 158 22 68 59 -39 22;iw9_lm_slima -513 -79 547 219 -6 28 49 -56 73;
iw9_pi_decho -324 -51 117 202 -17 146 84 -45 17;iw9_pi_dechoauto -324 -51 117 208 -17 22 82 -39 17;iw9_pi_golf17 -279 -45 112 197 -17 0 77 -39 11;
iw9_pi_golf18 -279 -45 112 197 -17 0 77 -34 11;iw9_pi_mike2011 -285 -45 106 208 -17 22 81 -39 17;iw9_pi_papa220 -273 -51 112 197 -22 17 80 -34 17;
iw9_pi_swhiskey -368 -51 190 208 -28 169 91 -28 17;iw9_pi_tango9 -363 -73 179 349 -39 158 45 -56 -6;iw9_sh_charlie725 -687 -34 513 180 -11 90 97 -34 6;
iw9_sh_mbravo -614 -39 452 174 -17 79 95 -34 22;iw9_sh_mike1014 -608 -39 435 158 -11 73 73 -34 22;iw9_sh_mviktor -547 -51 363 214 -17 68 43 -34 -6;
iw9_sh_tsierra12 -491 -56 329 202 -11 22 63 -51 68;iw9_sh_vecho -480 -56 335 236 -11 62 34 -34 214;
iw9_sm_acharlie45 -491 -112 318 248 -22 28 34 -45 236;iw9_sm_acharlie9 -424 -112 257 315 -17 -6 34 -51 292;
iw9_sm_alpha57 -508 -62 380 174 -28 -6 68 -45 0;iw9_sm_apapa -491 -96 329 231 -17 22 62 -51 141;iw9_sm_aviktor -508 -73 340 248 -22 17 32 -62 236;
iw9_sm_beta -497 -73 346 163 -6 22 61 -56 68;iw9_sm_mpapa5 -486 -73 329 231 -28 0 29 -68 219;iw9_sm_mpapa7 -413 -96 268 253 -28 -6 38 -79 6;
iw9_sm_mpapax -486 -62 296 264 -17 39 34 -51 248;iw9_sm_papa90 -424 -112 268 124 -17 -6 46 -51 101;iw9_sm_sdelta -569 -68 396 236 -28 -6 39 -56 0;
iw9_sm_victor -486 -107 318 281 -22 6 47 -73 6;iw9_sn_alpha50 -687 -107 541 141 -11 39 75 -79 -6;iw9_sn_india -497 -129 474 169 -17 28 73 -101 96;
iw9_sn_limax -474 -135 391 191 -6 -11 70 -101 34;iw9_sn_mromeo -474 -118 424 135 -11 51 70 -84 0;iw9_sn_walpha -486 -112 352 158 -6 6 67 -84 45;
jup_cp01_sh_aromeo410 -491 -56 318 219 -17 39 50 -34 0;jup_cp01_sm_coscar635 -491 -68 380 259 -17 28 38 -51 73;
jup_cp01_sm_pcharlie9 -497 -62 368 225 -22 45 48 -39 -6;jup_cp05_lm_halpha -486 -62 346 197 -28 39 48 -39 -6;
jup_cp06_ar_falpha -486 -146 407 214 -17 -17 68 -129 22;jup_cp08_br_xmike5 -519 -112 463 197 -34 6 47 -62 11;
jup_cp15_lm_mkilo3 -486 -107 419 169 -11 34 60 -39 68;jup_cp24_pi_glima21 -273 -45 112 191 -22 17 83 -39 11;
jup_jp01_ar_golf36 -536 -107 486 202 -22 45 44 -90 0;jup_jp01_dm_slima8 -474 -84 452 135 -17 45 69 -39 0;
jup_jp01_lm_mgolf36 -491 -96 340 186 -11 39 45 -79 0;jup_jp02_ar_bromeo805 -502 -118 407 231 -28 28 38 -62 11;
jup_jp02_br_bromeo2 -502 -112 497 214 -22 34 45 -56 11;jup_jp02_dm_bromeop -480 -62 419 169 -6 22 68 -51 -11;
jup_jp02_sm_scharlie3 -430 -96 285 214 -17 22 29 -62 202;jup_jp03_br_aromeo200 -508 -112 419 208 -28 17 45 -56 45;
jup_jp04_sm_lwhiskey -491 -73 335 225 -28 45 26 -56 169;jup_jp04_sm_umike -497 -96 340 248 -39 56 27 -79 169;
jup_jp05_ar_foxtrot2000 -497 -101 357 259 -11 6 64 -73 101;jup_jp06_lm_pkilop -670 -73 525 202 -17 51 49 -56 17;
jup_jp07_pi_uzulum -318 -101 134 219 -22 -39 51 -79 79;jup_jp07_sm_uzulu -486 -84 357 236 -17 56 42 -51 62;
jup_jp07_sm_uzulup -346 -68 229 259 -22 56 28 -39 253;jup_jp08_ar_qbravo97 -541 -129 424 225 -17 -6 73 -90 0;
jup_jp08_lm_qbravo95lsw -480 -101 301 163 -11 0 74 -96 0;jup_jp09_sh_oromeo12 -441 -90 307 202 -22 6 33 -62 186;
jup_jp10_sn_cdelta50 -502 -90 625 174 -11 68 68 -84 17;jup_jp12_pi_mike93 -296 -45 117 186 -17 135 88 -34 17;
jup_jp13_dm_svictork -480 -56 380 135 -17 34 54 -34 0;jup_jp13_sn_svictor -380 -118 346 141 -11 22 50 -90 6;
jup_jp14_pi_rsierra12 -391 -107 201 174 -62 96 91 -84 -6;jup_jp16_sh_recho870 -513 -39 357 146 -17 79 95 -34 22;
jup_jp17_sn_hsierra -413 -124 547 180 -17 22 15 -96 39;jup_jp19_ar_acharlie -491 -101 513 242 -22 11 43 -62 17;
jup_jp19_br_acharlie450 -536 -101 502 304 -17 11 44 -62 6;jup_jp19_dm_acharlied -502 -62 435 174 -22 34 68 -39 0;
jup_jp20_lm_evictor -502 -84 424 191 11 45 43 -51 39;jup_jp25_ar_talpha95 -491 -107 335 231 -17 28 65 -73 79;
jup_jp25_sm_talpham -486 -107 307 309 -17 22 66 -79 118;jup_jp28_lm_rpapa20 -419 -101 391 180 -22 39 46 -39 0;
jup_jp31_dm_compound -363 -124 123 281 163 22 45 -56 169;jup_jp32_pi_mpapa9 -419 -68 212 253 -6 68 38 -34 56;
jup_jp34_ar_balpha27 -486 -107 346 174 -17 45 52 -73 45;jup_jp35_sn_moscar -597 -118 435 163 -22 51 69 -112 34;
jup_jp36_ar_anov94 -647 -90 497 248 -22 6 46 -56 34;jup_jp36_sn_boscar -480 -96 402 191 -11 45 46 -84 6;
jup_jp37_dm_kappa98 -558 -34 508 152 -11 84 94 -34 11;jup_jp38_sh_spapa12 -659 -45 491 174 -17 79 69 -34 56;
jup_jp40_br_hcharlie36 -670 -79 530 202 -11 56 67 -51 39;jup_jp41_sm_kpappa50 -491 -79 329 152 -28 11 50 -62 22;
jup_jp44_ar_stango44 -709 -101 541 231 -56 39 48 -62 0;]]
 function G.gsSpot(ref,cat)   -- the point of a gun a slot's line ends on
  local a=G.gsSpotT if not a then a={} G.gsSpotT=a for r,v in G.GSBOX:gmatch('([%w_]+) ([%-%d ]+);') do local t={} for n in v:gmatch('%-?%d+') do t[#t+1]=tonumber(n) end a[r]=t end end
  local b=a[tostring(ref)] or {-530,-79,396,236,-22,28,46,-70,40}
  local x0,y0,x1,y1,my,sy,mg,ty,by=b[1],b[2],b[3],b[4],b[5],b[6],b[7]/100,b[8],b[9] local w,h=x1-x0,y1-y0 local pistol=tostring(ref):find('_pi_',1,true)~=nil
  local gx if pistol then mg=math.max(mg,0.75) gx=mg elseif mg>0.72 then mg=0.5 gx=0.68 elseif mg>0.56 then gx=mg-0.24 else gx=math.min(mg+0.22,0.72) end
  local low=b[7]/100==mg or pistol
  if cat=='muzzle' then return x0+6,my elseif cat=='frontpiece' then return x0+w*0.16,my elseif cat=='extra' then return x0+w*0.27,my-6
  elseif cat=='optic' then return x0+w*0.56,ty+4 elseif cat=='backpiece' or cat=='stockpad' then return x1-10,pistol and my+30 or sy
  elseif cat=='undermount' then return x0+w*(pistol and 0.3 or 0.31),math.min(by,my+60)-6 elseif cat=='magazine' then return x0+w*mg,low and y1-h*(pistol and 0.06 or 0.2) or my+60
  elseif cat=='gunperk' then return x0+w*mg,my+(low and h*0.2 or 20) elseif cat=='reargrip' then return x0+w*gx,my+(y1-my)*0.45 end
  return x0+w*0.6,my+h*0.15 end
 function G.uLegend(p,t) if type(G.cfg)=='table' and (G.cfg.pad_connected==true or G.cfg.pad_connected==1) then G.ut(p,t,-904,503,1808,24,19,'l',G.UC.dim) end end
 G.playText={}
 function G.playSummary()
  local lab=(G.lobbyLab and G.lobbyLab()) or labSel(); if not lab then return '','','' end   -- [lobby] a guest: the host's
  local ref=lab.selectedMap or 'mp_mgl_slaughterhouse'
  local mapName=ref
  for _,m in ipairs(rawget(_G,'ProjectWZMMPMaps') or {}) do if m.ref==ref then mapName=m.name end end
  if mapName=='mp_mgl_nuketown' then mapName='NUKETOWN' end   -- [season]
  for _,m in ipairs(BRMAPS) do if m.ref==ref then mapName=m.name end end
  local mode,bots
  if isMPMap(ref) then
   mode='TEAM DEATHMATCH' for _,m in ipairs(rawget(_G,'ProjectWZMMPModes') or {}) do if m.ref==lab.mpMode then mode=m.name end end
   local a,o=teamBots(lab)
   local ffa=false for _,m in ipairs(rawget(_G,'ProjectWZMMPModes') or {}) do if m.ref==lab.mpMode and m.ffa then ffa=true end end
   local d=(DIFF[(tonumber(lab.botDifficultyOpponents) or lab.botDifficulty or 0)+1] or '')
   if ffa then bots=(a+o)..' BOTS  |  '..d   -- [side] free-for-all: no sides
   elseif G.sideName then local sd=G.lobbySide and G.lobbySide() or G.side() bots=G.sideName(sd)..' '..a..'  VS  '..G.sideName(1-sd)..' '..o..'  |  '..d   -- [lobby]
   else bots=a..' + '..o..' BOTS  |  '..d end
  else
   mode=({[1]='BATTLE ROYALE SOLOS',[2]='BATTLE ROYALE DUOS',[3]='BATTLE ROYALE TRIOS',[4]='BATTLE ROYALE QUADS'})[lab.squadSize or 2] or 'BATTLE ROYALE'
   local b=ref=='mp_mgl_verdansk' and lab.botsVerdansk or lab.botsRebirth; if type(b)~='number' then b=31 end
   bots=b..' BOTS  |  '..(DIFF[(tonumber(lab.brDifficulty) or 4)+1] or '')
   local bm=type(rawget(_G,'ProjectWZMBRMode'))=='function' and ProjectWZMBRMode(lab.brResurgence)   -- [moremodes]
   if bm then mode=mode:gsub('BATTLE ROYALE',bm.name)
   elseif (tonumber(lab.brResurgence) or 1)==2 and ref=='mp_mgl_verdansk' and rawget(_G,'ProjectWZMRumbleTest')==true then mode=mode:gsub('BATTLE ROYALE','RUMBLE')   -- [rumble]
   elseif (tonumber(lab.brResurgence) or 1)==3 and ref=='mp_mgl_escape4' and (G.lobbyView or type(rawget(_G,'ProjectWZMPCMode'))=='function' and ProjectWZMPCMode('ProjectWZMZombieTest')) then mode=mode:gsub('BATTLE ROYALE','ZOMBIE ROYALE')   -- [zxp]
   elseif (tonumber(lab.brResurgence) or 1)==4 and ref=='mp_mgl_escape4' and (G.lobbyView or type(rawget(_G,'ProjectWZMPCMode'))=='function' and ProjectWZMPCMode('ProjectWZMHavocTest')) then mode=mode:gsub('BATTLE ROYALE','HAVOC RESURGENCE')   -- [havoc]
   elseif (tonumber(lab.brResurgence) or 1)~=0 and ((rawget(_G,'ProjectWZMBRResurgence') or {})[ref]) then mode=mode:gsub('BATTLE ROYALE','RESURGENCE') end
  end
  return mapName,mode,bots
 end
 -- [ui2] SELECT MAP and SELECT MODE: tiles, a click selects, a second click or the yellow button takes it
 G.MODECAT={{'CLASSIC','war dm conf arena front'},{'OBJECTIVE','dom koth ctf hq control dd grnd grind tdef tjugg rugby blitz assault'},{'ROUNDS','sd cyber siege ko vip rescue'},{'PARTY','gun infect havoc bitparty oic aon bounty survival'}}
 function G.uwrap(p,t,x,y,w,n,size,c) local l='' for wd in (tostring(t)..' '):gmatch('(%S+)%s') do if #l+#wd+1>n then G.ut(p,l,x,y,w,size*1.3,size,'l',c) y=y+size*1.4 l=wd else l=l=='' and wd or l..' '..wd end end
  if l~='' then G.ut(p,l,x,y,w,size*1.3,size,'l',c) y=y+size*1.4 end return y end
 function G.uPick(o,kind,lab,ro,reopen)
  local C,ut=G.UC,G.ut local mp=isMPMap(lab.selectedMap) local key=G.hubKey() G.uScr=nil G.uSel=G.uSel or {}
  local tabs={} for i,t in ipairs({'PLAY',key=='dmz' and 'STASH' or 'LOADOUTS','OPERATORS','BARRACKS'}) do local n=i tabs[i]={t,i>1 and function() G.playClose() local a=G.pcTabActs and G.pcTabActs[n] if a then a() end end or nil} end
  if key=='dmz' then tabs=G.dmzTabs(1) end
  G.ubar(o,key=='dmz' and 'DMZ' or key=='mp' and 'MULTIPLAYER' or 'WARZONE',function() G.playClose() end,tabs,1)
  local function deny() G.log[#G.log+1]='log:lobby: '..kind..' page is read-only (set by the host)' end
  local PX,PW=544,360 rect(o,PX,-384,PW,868,C.card,1) G.uhead(o,'SELECTED',PX,-420,PW)
  local groups={} local use,now local title,sub,desc local second
  if kind=='map' then now=lab.selectedMap
   local sec=G.section() local function add(t,l) if #l>0 then groups[#groups+1]={t=t,l=l} end end
   if sec~='wz' then local l={} for _,m in ipairs(rawget(_G,'ProjectWZMMPMaps') or {}) do l[#l+1]={ref=m.ref,name=m.name,mp=true} end add(sec and 'MAP' or 'MULTIPLAYER',l) end
   if sec~='mp' then local l={} for _,m in ipairs(BRMAPS) do if key~='dmz' or G.dmzMap(m.ref) then l[#l+1]={ref=m.ref,name=m.name} end end add(sec and 'MAP' or 'BATTLE ROYALE',l) end   -- DMZ: Rebirth or Verdansk
   use=function(ref) if G.noVd(ref) then G.playClose() G.bo6Ask(0,'THIS MAP NEEDS BO6 GUNS OFF','THE GAME CANNOT HOLD VERDANSK AND THE BO6 GUNS AT ONCE.') return end   -- [bo6vd]
    setMap(lab,ref) if not isMPMap(ref) and lab.squadSize~=1 and lab.squadSize~=2 and lab.squadSize~=3 and lab.squadSize~=4 then lab.squadSize=2 end G.playClose() end
  elseif mp then now=lab.mpMode local okf=rawget(_G,'ProjectWZMModeOK') local by={} for i,c in ipairs(G.MODECAT) do groups[i]={t=c[1],l={}} for r in c[2]:gmatch('%S+') do by[r]=i end end
   for _,m in ipairs(rawget(_G,'ProjectWZMMPModes') or {}) do if not okf or okf(lab.selectedMap,m.ref) then local l=groups[by[m.ref] or 4].l l[#l+1]={ref=m.ref,name=m.name,desc=MODEDESC[m.ref]} end end
   use=function(ref) lab.mpMode=ref G.playClose() end second={'CHANGE RULES',function() G.playOpen(G.playParent,'rules') end}
  else now=lab.squadSize groups[1]={t='SQUAD SIZE',l={}}
   for _,n in ipairs(key=='dmz' and {3} or {1,2,3,4}) do groups[1].l[#groups[1].l+1]={ref=n,name=({'SOLOS','DUOS','TRIOS','QUADS'})[n],desc=n==1 and 'Every player on their own.' or 'Squads of '..n..'. Bots fill the free places.'} end
   use=function(ref) lab.squadSize=ref G.playClose() end if key~='dmz' then second={'BOTS AND GAME MODE',function() G.playOpen(G.playParent,'bots') end} end end
  local cur=G.uSel[kind] if cur==nil then cur=now end local it local rows={}
  local th=kind=='map' and 202 or 88
  for gi,g in ipairs(groups) do if #g.l>0 then local nr=math.ceil(#g.l/4)
   rows[#rows+1]={h=36,draw=function(y) G.uhead(o,g.t,-904,y,1404,kind=='map' and #g.l or nil) end}
   for r=1,nr do rows[#rows+1]={h=th+12+(r==nr and 18 or 0),draw=function(y) for c=1,4 do local m=g.l[(r-1)*4+c] if m then local x=-904+(c-1)*354
     rect(o,x,y,342,th,C.card,1) if m.ref==now then rect(o,x,y+th-4,342,4,C.ye,1) end
     if kind=='map' then mapImage(o,m.ref,x,y,342,150) if G.noVd(m.ref) then rect(o,x,y,342,150,0,0.7) ut(o,'BO6 GUNS OFF ONLY',x+10,y+62,322,30,21,'c',C.wh) end ut(o,m.name,x+18,y+162,306,30,23,'l',C.wh) else ut(o,m.name,x+20,y+29,310,30,23,'l',C.wh) end
     if m.ref==cur then G.ubox(o,x,y,342,th,C.ye,3) end local ref=m.ref
     G.uhit(o,(kind=='map' and 'WZMPlayMap_' or mp and 'WZMPlayMode_' or 'WZMPlaySquad_')..tostring(ref),x,y,342,th,function() if cur==ref and not ro then use(ref) else G.uSel[kind]=ref reopen() end end) end end end} end
   for _,m in ipairs(g.l) do if m.ref==cur then it=m end end end end
  G.uscroll(o,kind,rows,-904,1404,-420,484,reopen)
  if it then local y=-364
   if kind=='map' then mapImage(o,it.ref,PX,-384,PW,202) y=-160 end
   ut(o,it.name,PX+24,y,PW-40,42,#it.name>17 and 25 or 34,'l',C.wh) y=y+50
   local d=kind=='map' and (G.noVd(it.ref) and 'Not with the BO6 guns: the game cannot hold both at once. Set BO6 GUNS to OFF to play here.' or it.mp and 'Multiplayer map.' or key=='dmz' and 'Loot, survive, extract.' or 'Battle royale map.') or it.desc if d then y=G.uwrap(o,string.upper(d),PX+24,y,PW-40,32,18,C.gr) end
   if kind=='map' and G.moodList(it.ref) then local ms=G.moodList(it.ref) local now,p=G.mapMood(it.ref),#ms>3 and 79 or 106 y=y+16 G.uhead(o,'TIME AND WEATHER',PX+24,y,PW-48) y=y+36   -- [rain]
    for i,m in ipairs(ms) do local x,w=PX+24+(i-1)*p,p-6 rect(o,x,y,w,58,m[1]==now and C.ye or C.btn,1) ut(o,m[2],x,y+17,w,30,#ms>3 and 18 or 21,'c',m[1]==now and 0x0A0B0D or C.wh)
     G.uhit(o,'WZMPlayMood_'..m[1],x,y,w,58,function() if ro then return deny() end local v=m[1] if v==3 and ms.day then v=0 end if ms.key=='verdansk_snow' then v=v==3 and 1 or 0 end G.cfg[ms.key]=v G.cmd(ms.key,v) reopen() end) end
    y=y+70 end
   if kind=='mode' and mp then y=G.urow(o,'RULES',G.rulesSummary()=='GAME DEFAULTS' and 'DEFAULT' or 'CHANGED',PX+24,y+14,PW-48) end
   if ro then G.uwrap(o,G.lobbyHostLabel()..'. ONLY THE HOST CAN CHANGE THIS.',PX+24,400,PW-40,30,19,C.ye)
   else G.ubtn(o,'WZMUiUse',it.ref==now and 'KEEP' or kind=='map' and G.noVd(it.ref) and 'BO6 GUNS OFF' or kind=='map' and 'USE THIS MAP' or 'USE THIS MODE',PX+24,second and 316 or 394,PW-48,66,true,function() use(it.ref) end)
    if second then G.ubtn(o,'WZMUiSecond',second[1],PX+24,394,PW-48,66,false,second[2],22) end end end
  G.uLegend(o,'A  SELECT      B  BACK')
 end
 function G.playClose() local o=G.playOverlay;G.playOverlay=nil;G.navFocus.play=nil;if o then pcall(function()o:RemoveFromParent()end) if G.pcRoot and not G.opRoot and not G.bkRoot then pcall(G.pcRoot.SetAlpha,G.pcRoot,1) end end end
 function G.playOpen(parent,kind,tab)
  local keep=(kind=='stash' or kind=='map' or kind=='mode') and G.playKind==kind and G.playOverlay~=nil   -- [ui2] a redraw keeps the controller's place
  local kf=keep and G.navFocus.play or nil G.playClose();G.navFocus.play=kf;if not parent then return end
  local lab=labSel();if not lab then return end
  -- [lobby] a guest in a lobby: the host's settings, read-only (only BACK, the tabs and the own side work)
  local ro=G.lobbyLab and G.lobbyLab() if ro then lab=ro end
  if kind=='stash' or kind=='ready' then ro=nil end   -- [ready] a guest's own loadout
  local hit,button=hit,button
  if ro then
   local h0,b0=hit,button
   local function free(id) return id=='WZMPlayBack' or id:find('^WZMPlayTab') or id:find('^WZMPlayBotsSide') end
   local function deny() G.log[#G.log+1]='log:lobby: '..tostring(kind)..' page is read-only (set by the host)' end
   hit=function(p,id,x,y,w,h,a) return h0(p,id,x,y,w,h,free(id) and a or deny) end
   button=function(p,id,v,x,y,w,h,s,a,z) return b0(p,id,v,x,y,w,h,s,free(id) and a or deny,z) end
  end
  G.playParent=parent;G.playKind=kind
  local function reopen(t) G.playOpen(parent,kind,t) end
  local o=LUI.UIButton.new();o.id='WZMPlayPage';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0) G.rootTap(o)
  if kind=='ready' then   -- [ready] the pop-up over the main menu
   rect(o,-1600,-900,3200,1800,0,0.78) G.readyPage(o)
   o:registerEventHandler('button_secondary',function() G.readyClose('back') return true end)
   G.playOverlay=o;G.playTop=G.topName;parent:addElement(o) return
  end
  if kind=='stash' or kind=='map' or kind=='mode' then   -- [ui2] pages with their own bar
   rect(o,-1600,-900,3200,1800,G.UC.bg,1) if kind=='stash' then G.stashPage(o) else if not keep then G.uSel={} G.uTop[kind]=nil end G.uPick(o,kind,lab,ro,function() G.playOpen(parent,kind) end) end
   o:registerEventHandler('button_secondary',function() G.playClose() return true end)
   G.playOverlay=o;G.playTop=G.topName;parent:addElement(o) if G.pcRoot then pcall(G.pcRoot.SetAlpha,G.pcRoot,0) end return
  end
  local bg=rect(o,-1600,-900,3200,1800,0,0.97)   -- whole screen; a stretched image only covered the parent's safe area (Retroid)
  if kind~='section' then G.ubar(o,kind=='bots' and 'BOTS' or 'MATCH RULES',function() G.playClose() end) end
  if ro then colored(text(o,G.lobbyHostLabel()..'  |  ONLY THE HOST CAN CHANGE THIS',0,-510,930,30,22,true),ACCENT) end   -- [lobby]
  local mp=isMPMap(lab.selectedMap)
  local ownBack=false   -- [gfxui] pages drawn by G.listPage bring their own BACK
  if kind=='section' then   -- [section] the start screen: WARZONE, MULTIPLAYER or DMZ
   -- (Luka 2026-12-17: a big banner top middle, below it in the middle three lines)
   local cur=G.isDMZ() and 'dmz' or G.section()
   colored(text(o,'WARZONE MOBILE',-900,-330,1800,110,104,false),16777215)
   colored(text(o,'RECOMPILED',-900,-215,1800,70,60,false),ACCENT)
   rect(o,-160,-130,320,6,ACCENT,1)
   local rows={{'wz','WARZONE','BATTLE ROYALE  |  RESURGENCE'},{'mp','MULTIPLAYER','TEAM MODES ON SMALL MAPS'},{'dmz','DMZ','LOOT, SURVIVE, EXTRACT'}}
   for i,c in ipairs(rows) do
    local w,h=760,104;local x=-w/2;local y=-60+(i-1)*130
    local sel=cur==c[1]
    rect(o,x,y,w,h,PANEL,0.92)
    if sel then rect(o,x,y,10,h,ACCENT,1) end
    colored(text(o,c[2],x,y+8,w,60,54,false),sel and ACCENT or 16777215)
    colored(text(o,c[3],x,y+66,w,28,20,false),GREY)
    local sc=c[1];hit(o,'WZMPlaySec_'..sc,x,y,w,h,function()G.secSet(sc);G.playClose()end)
   end
   -- [ftue] TRAINING: the game's own first-boot orientation match (mp_mgl_ftue_downtown), started by defaultLua.lua
   if not G.android then button(o,'WZMPlayTraining','TRAINING',330,470,600,64,false,function()   -- PC only: Android lacks the runtime part
    local st=rawget(_G,'ProjectWZMMatchStart')
    local top=LUI.FlowManager.GetStackTop(LUI.FlowManager.GetFlowManager(LUI.primaryRoot))
    if type(st)=='table' and st.startTraining and st.phase=='idle' and top and top.menu then
     G.playClose();G.log[#G.log+1]='log:training: tutorial match (mp_mgl_ftue_downtown)';st.startTraining(top.menu)
    end
   end,28) end
  elseif kind=='bots' then
   -- [gfxui] the settings page's layout (G.listPage): rows with a description and a value field
   local L={}
   local function sel(id,label,desc,values,cur,setf,fmt,free)
    local opts={} for _,v in ipairs(values) do opts[#opts+1]={v,fmt and fmt(v) or tostring(v)} end
    L[#L+1]={id=id,label=label,desc=desc,opts=opts,cur=cur,set=setf,free=free}
   end
   local title,note
   if mp then
    local a,op=teamBots(lab)
    local function setA(v) lab.botsAllies=v;lab.botsOpponents=op;lab.botsMP=math.max(1,v+op) end
    local function setO(v) lab.botsOpponents=v;lab.botsAllies=a;lab.botsMP=math.max(1,a+v) end
    local sd=G.side and G.side() or 0
    local own=sd if ro then sd=G.lobbySide() end   -- [lobby] a guest: the bots of the host's side
    local ffa=false for _,m in ipairs(rawget(_G,'ProjectWZMMPModes') or {}) do if m.ref==lab.mpMode and m.ffa then ffa=true end end
    local dfmt=function(v) return DIFF[v+1] end
    L[#L+1]={head=G.SIDES[sd]..(ro and ' BOTS  (HOST\'S SIDE)' or ' BOTS  (YOUR SIDE)')}
    sel('allies','BOTS','Bots on '..(ro and 'the host\'s' or 'your')..' side, next to you',{0,1,2,3,4,5},a,setA)
    sel('alliesDiff','DIFFICULTY','REALISTIC = VETERAN that moves, aims and shoots more like a player',{0,1,2,3,5},tonumber(lab.botDifficultyAllies) or lab.botDifficulty or 0,function(v)lab.botDifficultyAllies=v end,dfmt)
    L[#L+1]={head=G.SIDES[1-sd]..' BOTS'}
    sel('opp','BOTS','Bots on the other side',{0,1,2,3,4,5,6},op,setO)
    sel('oppDiff','DIFFICULTY','REALISTIC = VETERAN that moves, aims and shoots more like a player',{0,1,2,3,5},tonumber(lab.botDifficultyOpponents) or lab.botDifficulty or 0,function(v)lab.botDifficultyOpponents=v;lab.botDifficulty=v end,dfmt)
    -- [side] the side you play (also X / T on this page and on the main menu)
    L[#L+1]={head='YOUR SIDE'}
    sel('side','SIDE',G.android and 'X switches it here and on the main menu' or 'X / T switch it here and on the main menu',{0,1},own,function(v) if G.side()~=v then G.sideSet(v) end end,function(v) return G.SIDES[v] end,true)
    local mn='MULTIPLAYER' for _,m in ipairs(rawget(_G,'ProjectWZMMPModes') or {}) do if m.ref==lab.mpMode then mn=m.name end end
    title=mn
    note=ro and (G.lobbyHostLabel()..'. ONLY THE HOST CAN CHANGE THE BOTS.') or (ffa and ('FREE-FOR-ALL: NO SIDES, ALL '..(a+op)..' BOTS PLAY FOR THEMSELVES.') or ('12 PLAYERS AT MOST: YOU + 5 '..G.SIDES[sd]..' BOTS AGAINST 6 '..G.SIDES[1-sd]..' BOTS.'))
   else
    local key=lab.selectedMap=='mp_mgl_verdansk' and 'botsVerdansk' or 'botsRebirth'
    local max=(rawget(_G,'ProjectWZMBRBots') or {})[lab.selectedMap] or 31
    local cap=(rawget(_G,'ProjectWZMBRSquadCap') or {})[lab.selectedMap]   -- [br150] at most 50 squads
    if cap and lab.brResurgence~=2 then max=math.min(max,cap*(lab.squadSize or 1)-1) end
    local b=type(lab[key])=='number' and lab[key] or 31
    local counts={} local seen={}
    for _,v in ipairs({1,2,4,8,12,16,20,24,28,31,36,40,44,48,52,56,60,64,80,99,120,149,max,b}) do if v>=1 and v<=max and not seen[v] then seen[v]=true;counts[#counts+1]=v end end
    table.sort(counts)
    L[#L+1]={head='BOTS'}
    sel('brBots','BOTS','Up to '..max..' on this map',counts,b,function(v) lab[key]=v end,function(v) return v..' BOTS' end)
    sel('brDiff','DIFFICULTY','ELITE = VETERAN with sharper aim and faster reactions; they hunt more',{0,1,2,3,4},tonumber(lab.brDifficulty) or 4,function(v)lab.brDifficulty=v end,function(v)return DIFF[v+1]end)
    if (rawget(_G,'ProjectWZMBRResurgence') or {})[lab.selectedMap] then
     -- [rumble] Verdansk: RUMBLE too (two teams in one area, respawns). Hidden until the bots move in it (2026-12-10: area,
     -- teams and tickets work, the bots stand still); dev: rawset(_G,'ProjectWZMRumbleTest',true) shows it.
     local vd=lab.selectedMap=='mp_mgl_verdansk' and rawget(_G,'ProjectWZMRumbleTest')==true
     -- [zxp] Rebirth: ZOMBIE ROYALE (sub-mode zxp, defaultLua.lua)
     local pcm=rawget(_G,'ProjectWZMPCMode') local function pcOK(f) if type(pcm)=='function' then return pcm(f) end return rawget(_G,f)==true end
     local zx=lab.selectedMap=='mp_mgl_escape4' and (pcOK('ProjectWZMZombieTest') or ro and tonumber(lab.brResurgence)==3)   -- ro: a guest sees the host's mode
     -- [havoc] Rebirth: HAVOC (Resurgence + the game's random modifiers)
     local hv=lab.selectedMap=='mp_mgl_escape4' and (pcOK('ProjectWZMHavocTest') or ro and tonumber(lab.brResurgence)==4)
     local cur=tonumber(lab.brResurgence) or 1 if cur==2 and not vd then cur=1 end if cur==3 and not zx then cur=1 end if cur==4 and not hv then cur=1 end
     local bmf=rawget(_G,'ProjectWZMBRMode') local bm=type(bmf)=='function' and bmf(cur) or nil   -- [moremodes]
     if not bm and (cur<2 or cur>4) then cur=cur~=0 and 1 or 0 end
     local opts={1,0} if vd then opts[#opts+1]=2 end if zx then opts[#opts+1]=3 end if hv then opts[#opts+1]=4 end
     for _,m in ipairs(rawget(_G,'ProjectWZMBRModes') or {}) do if bmf and bmf(m.id) then opts[#opts+1]=m.id end end
     local bw=type(rawget(_G,'ProjectWZMBeta'))=='function' and ProjectWZMBeta() and ' BETA' or ''   -- a stable build does not say BETA
     L[#L+1]={head='MODE'}
     sel('brMode','MODE','Resurgence: skydive back in while a squad mate lives. Classic: the gulag'..(vd and '. Rumble: two teams in one area' or '')..(zx and '. Zombie Royale: the eliminated come back as zombies' or '')..(hv and '. Havoc: Resurgence with random modifiers' or '')..(bm and ('. '..bm.name..': '..bm.desc) or ''),opts,cur,function(v)lab.brResurgence=v end,function(v)return v==1 and 'RESURGENCE' or v==2 and 'RUMBLE' or v==3 and 'ZOMBIE ROYALE'..bw or v==4 and 'HAVOC'..bw or (bmf and bmf(v) and bmf(v).name) or 'CLASSIC' end)
     if vd and cur==2 then
      local AREAS={'random','storage','port','quarry','lumber','boneyard','farm','downtown','promeast'}
      local NAMES={random='RANDOM',storage='STORAGE TOWN',port='PORT',quarry='QUARRY',lumber='LUMBER',boneyard='BONEYARD',farm='FARMLAND',downtown='DOWNTOWN',promeast='PROMENADE EAST'}
      local ai=1 for i,a in ipairs(AREAS) do if a==(lab.rumbleArea or 'random') then ai=i end end
      local idx={} for i=1,#AREAS do idx[i]=i end
      sel('brArea','AREA','Where the two teams fight',idx,ai,function(v)lab.rumbleArea=AREAS[v] end,function(v)return NAMES[AREAS[v]] end)
     end
    end
    title='BATTLE ROYALE'
    note=ro and (G.lobbyHostLabel()..'. ONLY THE HOST CAN CHANGE THE BOTS.') or 'BOTS AND THEIR DIFFICULTY FOR BATTLE ROYALE ON THIS MAP.'
   end
   ownBack=true
   G.listPage(o,{kind='bots',title=title,note=note,lines=L,ro=ro and true or false,reopen=function() reopen(tab) end,
    deny=function() G.log[#G.log+1]='log:lobby: bots page is read-only (set by the host)' end,
    foot={{'WZMPlayBack','BACK',function()G.playClose()end,true}}})
  end
  if kind=='rules' then
   do
    -- [gfxui] the settings page's layout (G.listPage): rows with a description and a value field, scrolling
    ownBack=true
    local modeName=mp and 'MATCH RULES' or 'BATTLE ROYALE' for _,m in ipairs(rawget(_G,'ProjectWZMMPModes') or {}) do if m.ref==lab.mpMode then modeName=m.name end end
    local L={} local get=G.ruleShown or G.ruleValue
    for _,r in ipairs(G.rulesPage(mp)) do
     if G.RULEHEADS[r.key] then L[#L+1]={head=G.RULEHEADS[r.key]} end
     local opts={{-1,'GAME'}} for _,v in ipairs(r.vals) do opts[#opts+1]={v,r.fmt and r.fmt(v) or tostring(v)} end
     local rr=r L[#L+1]={id=r.key,label=r.label,desc=G.RULEDESC[r.key],opts=opts,cur=get(r) or -1,set=function(v) G.ruleSet(rr,v) end,dim=true}
    end
    G.listPage(o,{kind='rules',title=modeName,lines=L,ro=ro and true or false,reopen=function() reopen(tab) end,
     note=ro and (G.lobbyHostLabel()..'. ONLY THE HOST CAN CHANGE THESE.') or (mp and 'GAME = THE VALUE OF THE MODE. APPLIES TO EVERY MULTIPLAYER MODE AND TO LAN MATCHES YOU HOST.' or 'GAME = THE NORMAL GAME. BATTLE ROYALE KEEPS ITS OTHER RULES.'),
     deny=function() G.log[#G.log+1]='log:lobby: rules page is read-only (set by the host)' end,
     foot={{'WZMPlayBack','BACK',function()G.playClose()end,true},{'WZMRuleReset','RESET ALL',function()
      if ro then return end for _,r in ipairs(G.rulesPage(mp)) do if G.ruleValue(r) then G.ruleSet(r,-1) end end reopen(tab) end}}})
   end
  end
  if kind=='stash' then G.stashPage(o) end   -- [moremodes] DMZ stash
  if not ownBack then button(o,'WZMPlayBack','BACK',-300,470,600,64,false,function()G.playClose()end,28) end
  o:registerEventHandler('button_secondary',function()G.playClose();return true end)
  G.playOverlay=o;G.playTop=G.topName;parent:addElement(o)
  if G.pcRoot then pcall(G.pcRoot.SetAlpha,G.pcRoot,0) end   -- the main menu is not drawn under the page
 end
 -- ===== [side] SPECGRU / KORTAC (setting [game] team_side 0 / 1; _side_work/COORD.md) =====================================
 -- The game's own "selected superfaction" (customizationSetup.selectedOperatorIndex, OPERATOR.Get/SetSelectedOperatorIndex,
 -- 0 = WEST = SpecGru, 1 = EAST = KorTac) picks which of the two equipped operators the main menu shows
 -- (OPERATOR.GetLocalPlayerCharacterData), and the party sends it to the other lobby members
 -- (alwaysLoaded.activeParty.members.<i>.selectedOperatorIndex): it is the side here. In Multiplayer team 1 = axis =
 -- KORTAC, team 2 = allies = SPECGRU (Lobby.GetSuperFactionIndexFromTeam); defaultLua.lua puts the host on that team.
 G.SIDES={[0]='SPECGRU',[1]='KORTAC'}
 G.SIDECOL={[0]=7123199,[1]=16747076}   -- the lobby tags: light blue / orange
 function G.side() local v=type(G.cfg)=='table' and tonumber(G.cfg.team_side) return (v==1) and 1 or 0 end
 function G.sideName(s) if s==nil then s=G.side() end return G.SIDES[s] or 'SPECGRU' end
 local function sideGame() local v pcall(function() v=OPERATOR.GetSelectedOperatorIndex(0) end) return tonumber(v) end
 G.sideGame=sideGame
 -- the main menu scene shows the side's operator (the game's own main menu display, as defaultLua.lua refreshes it)
 function G.sideScene()
  local m=G.pcFor
  if not m or G.opRoot or G.topName~='MainMenuMobile' then return end   -- the OPERATORS page shows its own preview
  pcall(MainMenuMobileUtils.DisplayMainOperators,m,0)
  G.pcTorsoT=4   -- the picture mode's torso cut-out follows on the next tick
 end
 function G.sideApply(s,why)
  if sideGame()~=s then
   -- written straight into the player data of the stats groups 3..7 (like the operators page does):
   -- OPERATOR.SetSelectedOperatorIndex changes nothing in the mobile build
   local n=0
   for g=3,7 do if pcall(function() local f=PLAYER_DATA.IO(0,g).customizationSetup.selectedOperatorIndex if f:get()~=s then f:set(s) end end) then n=n+1 end end
   local ok=sideGame()==s
   G.log[#G.log+1]='log:side '..G.sideName(s)..' ('..why..', '..n..' groups'..(ok and '' or ', NOT TAKEN')..')'
   if not ok then G.sideFail=(G.sideFail or 0)+1 end
  end
  G.sideScene()
 end
 function G.sideSet(s)
  s=(s==1) and 1 or 0
  if type(G.cfg)~='table' then G.cfg={} end
  G.cfg.team_side=s;G.pending[#G.pending+1]='set:team_side='..s
  G.sideFail=nil;G.sideTeamAsk=nil;G.sideTT=9
  G.sideApply(s,'switched')
  if G.pcSideUpdate then pcall(G.pcSideUpdate) end
  G.pcLobbySig=nil
 end
 function G.sideToggle() G.sideSet(1-G.side()) end
 -- every tick in the front end: the game's selected superfaction follows the setting (a new profile / Lua state starts
 -- on the stored one; the game's own screens may change it)
 -- [side] PC: the runtime keeps our lobby slot on the side's team every frame until the match starts (lab_offline.c
 -- lab_side_keep_frame, like wzm_android.js sideKeep): party_requestTeam alone is undone by the game, which puts the
 -- host's slot back to team 0 and then balances it onto the team with fewer players (KORTAC with SPECGRU picked,
 -- player report 2026-12-07). side_keep = 0 (off: in a match, not the host, no team mode) / 1 KORTAC / 2 SPECGRU.
 function G.sideKeepTick()
  if G.android then return end
  local k=0
  local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end)
  if not ig then
   local host=true pcall(function() local h=Lobby.AreWePrivatePartyHost and Lobby.AreWePrivatePartyHost() if h==false then host=false end end)
   local mine=nil pcall(function() mine=LUI.DataSourceInGlobalModel.new('alwaysLoaded.activeParty.members.0.isMyPlayer'):GetValue(0) end)
   if host and mine~=false then local ok,w=pcall(G.sideTeamWant) if ok and (w==1 or w==2) then k=w end end
  end
  G.sideKeepN=(G.sideKeepN or 0)+1
  -- sent again every 5th tick: the runtime drops the keep when it is not refreshed for 15 s (this Lua state stops
  -- ticking once the match runs)
  if k~=G.sideKeepSent or G.sideKeepN%5==0 then G.sideKeepSent=k;G.pending[#G.pending+1]='set:side_keep='..k end
 end
 function G.sideTick()
  pcall(G.sideKeepTick)
  if type(G.cfg)~='table' or G.cfg.team_side==nil or (G.sideFail or 0)>=3 then return end
  local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end)
  if ig then return end
  local g=sideGame()
  if g~=nil and g~=G.side() then G.sideApply(G.side(),'restored') end
  pcall(G.sideTeamTick)
 end
 -- In a lobby party (LAN host or guest, or the local match lobby): ask for the side's team with the game's own console
 -- command party_requestTeam <team> (the host sets it, a guest's request goes to the host). The team is party member
 -- data, so every member sees it (the LOBBY list tags) and the match puts the player on it. BR / free-for-all: team 0.
 function G.sideTeamWant()
  local lab=labSel()
  local host=true
  pcall(function() local h=Lobby.AreWePrivatePartyHost and Lobby.AreWePrivatePartyHost() if h==false then host=false end end)
  local n=0 pcall(function() n=tonumber(Lobby.GetCurrentNumLobbyMembers(0)) or 0 end)
  if host or n<=1 then
   if not lab or not isMPMap(lab.selectedMap) then return 0 end
   for _,m in ipairs(rawget(_G,'ProjectWZMMPModes') or {}) do if m.ref==lab.mpMode and m.ffa then return 0 end end
  end
  return G.side()==1 and 1 or 2
 end
 function G.sideTeamTick()
  G.sideTT=(G.sideTT or 0)+1
  if G.sideTT%10~=0 then return end   -- every 2 s
  local n=0 pcall(function() n=tonumber(Lobby.GetCurrentNumLobbyMembers(0)) or 0 end)
  if n<1 then return end
  local cur
  for i=0,math.min(n,18)-1 do
   local mine pcall(function() mine=LUI.DataSourceInGlobalModel.new('alwaysLoaded.activeParty.members.'..i..'.isMyPlayer'):GetValue(0) end)
   if mine==true then pcall(function() cur=tonumber(LUI.DataSourceInGlobalModel.new('alwaysLoaded.activeParty.members.'..i..'.team'):GetValue(0)) end) break end
  end
  if cur==nil then return end
  local want=G.sideTeamWant()
  local lk=tostring(n)..'|'..tostring(G.sc and G.sc.ph or '')
  if want~=G.sideTeamLastWant or lk~=G.sideTeamLobbyKey then G.sideTeamLastWant=want;G.sideTeamLobbyKey=lk;G.sideTeamAsk=nil end   -- a new lobby / start asks again
  if cur==want or (want==0 and cur~=1 and cur~=2) then G.sideTeamAsk=nil return end
  G.sideTeamAsk=(G.sideTeamAsk or 0)+1
  if G.sideTeamAsk>5 then return end   -- not taken (no lobby party yet, or an old host): stop asking until it changes
  local ok,err=pcall(function() for k,v in pairs(Engine) do if tostring(k):find('b81a5136c5503e4',1,true) then v('party_requestTeam '..want,0) end end end)
  G.log[#G.log+1]='log:side: lobby team '..tostring(cur)..' -> party_requestTeam '..want..(ok and '' or (' error '..tostring(err)))
 end
 -- Lobby members (right side, like the PC game): names from the party model alwaysLoaded.activeParty.members.<i>,
 -- member index 0 = the lobby host. Rebuilt when the list changes (checked about once a second).
 local function lobbyMembers()
  local n=0;pcall(function() n=tonumber(Lobby.GetCurrentNumLobbyMembers(0)) or 0 end)
  local list={}
  for i=0,math.min(n,18)-1 do
   local name,idx,xuid,team,mine
   -- [side] the member's lobby team (party data, set by party_requestTeam): 1 = KORTAC, 2 = SPECGRU, 0 = none yet
   pcall(function() team=tonumber(LUI.DataSourceInGlobalModel.new('alwaysLoaded.activeParty.members.'..i..'.team'):GetValue(0)) end)
   pcall(function() mine=LUI.DataSourceInGlobalModel.new('alwaysLoaded.activeParty.members.'..i..'.isMyPlayer'):GetValue(0) end)
   pcall(function()
    name=LUI.DataSourceInGlobalModel.new('alwaysLoaded.activeParty.members.'..i..'.gamertag'):GetValue(0)
    idx=LUI.DataSourceInGlobalModel.new('alwaysLoaded.activeParty.members.'..i..'.memberIndex'):GetValue(0)
    xuid=tonumber(LUI.DataSourceInGlobalModel.new('alwaysLoaded.activeParty.members.'..i..'.xuid'):GetValue(0))
   end)
   name=tostring(name or ''):gsub('%(.*$','')
   -- bots of the last match stay in the member list (32-bit ids): players only
   if xuid and xuid<4294967296 then name='' end
   if name~='' and not name:find('xhash',1,true) and name:sub(1,1)~='@' then
    local me=(mine==true) or (type(G.pname)=='string' and G.pname~='' and name==G.pname)
    list[#list+1]={name=name,host=(tonumber(idx)==0),me=me,side=me and G.side() or (team==1 and 1) or (team==2 and 0) or nil}
   end
  end
  if G.lobbyDeadSig and #list>1 then local keep={} for _,m in ipairs(list) do if m.me then keep[1]=m end end if #keep==1 then list=keep end end   -- [lobby] a dead lobby's old list: alone
  if #list==0 then   -- not in a party: the local player alone (Android has no launcher name: the gamertag, else YOU)
   local nm=type(G.pname)=='string' and G.pname or ''
   if nm=='' then pcall(function() local g=tostring(Lobby.GetLobbyHostGamertag(0) or '') if not g:find('xhash',1,true) and g:sub(1,1)~='@' then nm=g:gsub('%(.*$','') end end) end
   if nm=='' then nm='YOU' end
   list[1]={name=nm,host=false,me=true,side=G.side()}
  end
  return list
 end
-- [moremodes] DMZ stash page (Luka 2026-12-17: "an inventory/stash system like the new DMZ / Arc Raiders"). The items
 -- come from lab_offline.c (cfg.dmz_stash.items: t 'G' gun / 'V' vest / 'B' backpack item with q how many and m its icon, l 1 = in the loadout, n name, p plates); a click
 -- sends "dmzl:<index>" (0-based), which moves the item between the stash and the loadout (2 guns, 1 vest). The
 -- loadout goes into the next DMZ match; dying loses it, extracting brings back what you carry. Empty = free loadout.
 function G.stashItems() local st=type(G.cfg)=='table' and type(G.cfg.dmz_stash)=='table' and G.cfg.dmz_stash or nil
  local L=st and type(st.items)=='table' and st.items or {}
  for _,x in ipairs(L) do local v=G.dbVal(x) if v and not x.n then x.n=v[1] x.m=v[4] end end   -- [dbase] a valuable comes with its loot name only
  return L end
-- ===== [dbase] DMZ base: bank, split stash, 3D printer, upgrades, vendor (Luka 2026-12-19: "split the stash up in 2 types,
 -- Weapons and Items", "an upgrades tab where you need to provide different items and an amount of cash", "craft stuff like
 -- backpacks, lethals", "a bank and bank upgrades, add as much from MW4 DMZ as possible") ==========================
 -- cfg.dmz_stash.k = {cash, synthetics, electronics, chemicals, metals, bank level, item level, weapon level}. Everything is
 -- one command, "dmzx:" (lab_offline.c dmz_trade_cmd / wzm_android.js dmzTradeCmd); prices and recipes are only here.
 -- As in MW4: bank $100,000 and $250,000 / $500,000 / $1,000,000 for $20,000 / $50,000 / $100,000 and intel; 40 items and 12 weapons
 -- at the start, +10 and +5 a level; four resources from broken-down junk; the vendor changes his stock every day.
 -- name, rarity, worth, icon, resource (1 synthetics 2 electronics 3 chemicals 4 metals) of every valuable (rt.c dmz_rows)
 G.DBV={bandage={'BANDAGE',0,300,'hud_icon_loot_bandage',1}, toothpaste={'TOOTHPASTE',0,200,'hud_icon_loot_toothpaste',3}, soothinglotion={'SOOTHING LOTION',0,250,'hud_icon_loot_cream',3},
  cannedfood={'CANNED FOOD',0,250,'hud_icon_loot_cans',4}, freshwater={'FRESH WATER',0,200,'hud_icon_loot_water_bottle',3}, lighter={'LIGHTER',0,300,'hud_icon_loot_lighter',4},
  lightbulb={'LIGHTBULB',0,250,'hud_icon_loot_lightbulb',2}, electrical_tape={'ELECTRICAL TAPE',0,250,'hud_icon_loot_electrical_tape',1}, screwdriver={'SCREWDRIVER',0,350,'hud_icon_loot_screwdriver',4},
  wrench={'WRENCH',0,350,'hud_icon_loot_wrench',4}, battery={'BATTERY',0,400,'hud_icon_loot_battery',2}, comicbook={'COMIC BOOK',1,600,'hud_icon_loot_comic',1},
  importedtea={'IMPORTED TEA',1,500,'hud_icon_loot_tea',3}, liquor={'LIQUOR',1,750,'hud_icon_loot_liquor',3}, wine={'WINE',1,800,'hud_icon_loot_wine_bottle_01',3},
  jumper_cables={'JUMPER CABLES',1,800,'hud_icon_loot_jumper_cables',2}, cephalexin={'ANTIBIOTICS',1,700,'hud_icon_loot_medical_bottle_01',3}, folder={'INTEL FOLDER',1,1000,'hud_icon_loot_intel_01',1},
  blow_torch={'BLOW TORCH',1,1200,'hud_icon_loot_torch',4}, drill={'DRILL',1,1300,'hud_icon_loot_drill',4}, electroniccomponents={'ELECTRONIC PARTS',1,1200,'hud_icon_loot_electric_components',2},
  thumb_drive={'THUMB DRIVE',1,1500,'hud_icon_loot_usb_stick',2}, car_battery={'CAR BATTERY',2,2000,'hud_icon_loot_car_battery',2}, butcher_cleaver={'BUTCHER CLEAVER',2,2000,'hud_icon_loot_butcher_cleaver',4},
  watch={'WATCH',2,2500,'hud_icon_loot_old_watch',4}, harddrive={'HARD DRIVE',2,2500,'hud_icon_loot_harddrive',2}, game_console={'GAME CONSOLE',2,3000,'hud_icon_loot_game_console',2},
  goldfish={'GOLDFISH',2,3000,'hud_icon_loot_sealion_fish',1}, folder_sensitive={'SENSITIVE FOLDER',2,3000,'hud_icon_loot_intel_02',1}, liquor_premium={'PREMIUM LIQUOR',2,2500,'hud_icon_loot_liquor',3},
  wine_aged={'AGED WINE',2,2500,'hud_icon_loot_wine_bottle_02',3}, laptop={'LAPTOP',3,4500,'hud_icon_loot_laptop',2}, gpu={'GRAPHICS CARD',3,5000,'hud_icon_loot_gpu',2},
  folder_classified={'CLASSIFIED FOLDER',3,5500,'hud_icon_loot_intel_03',1}, harddrive_encrypted={'ENCRYPTED HARD DRIVE',3,5000,'hud_icon_loot_harddrive',2}, gunoil_ancient={'ANCIENT GUN OIL',3,5000,'hud_icon_loot_gun_oil_02',3},
  wine_vintage={'VINTAGE WINE',3,5500,'hud_icon_loot_wine_bottle_03',3}, comicbook_firsted={'FIRST EDITION COMIC',3,6000,'hud_icon_loot_comic',1}, rare_dogbank={'RARE DOG BANK',4,9000,'hud_icon_loot_statue_dog',1},
  goldbar={'GOLD BAR',4,10000,'hud_icon_loot_gold',4}, prized_tiara={'PRIZED TIARA',4,12000,'hud_icon_loot_swamp_tiara',4}, cursed_skull={'CURSED SKULL',4,12000,'hud_icon_loot_skull',4},
  gold_swamp_tiara={'GOLD SWAMP TIARA',4,15000,'hud_icon_loot_swamp_tiara',4}, gold_skull={'GOLD SKULL',4,20000,'hud_icon_loot_skull',4}}
 G.DBI={self_revive='hud_icon_loot_revive', health_adrenaline='hud_icon_equipment_stim', armor_plate='hud_icon_loot_armor_plate', equip_gasmask='hud_icon_equipment_gas_mask', equip_gasmask_durable='hud_icon_equipment_gas_mask_durable',
  offhand_frag='hud_icon_equipment_frag', offhand_semtex='hud_icon_equipment_semtex', offhand_molotov='hud_icon_equipment_molotov', offhand_thermite='hud_icon_equipment_thermite', offhand_c4='hud_icon_equipment_c4',
  offhand_claymore='hud_icon_equipment_claymore', offhand_throwingknife='ui_mp_br_loot_icon_equipment_throwingknife', offhand_flash='hud_icon_equipment_flash', offhand_concussion='hud_icon_equipment_stun',
  offhand_smoke='hud_icon_equipment_smoke', offhand_snapshot='hud_icon_equipment_snapshot', super_armorbox='hud_icon_fieldupgrade_armor_box', super_munitionsbox='hud_icon_fieldupgrade_ammo_box',
  offhand_trophysystem='hud_icon_fieldupgrade_trophy', offhand_taccover='ui_mp_br_loot_icon_equipment_taccover', super_deadsilence='hud_icon_fieldupgrade_deadsilence', killstreak_uav_mgl='hud_icon_killstreak_uav',
  killstreak_clusterstrike_mgl='hud_icon_killstreak_mortar_strike', killstreak_precision_airstrike_mgl='hud_icon_killstreak_airstrike',
  backpack_medium='hud_icon_loot_backpack_medium', backpack_large='hud_icon_loot_backpack_large', plate_carrier_2='hud_icon_loot_armor_medium',
  plate_carrier_3='hud_icon_loot_armor_heavy', plate_carrier_2_comms='hud_icon_loot_armor_medium', plate_carrier_2_medic='hud_icon_loot_armor_medium',
  plate_carrier_2_stealth='hud_icon_loot_armor_medium', plate_carrier_3_comms='hud_icon_loot_armor_heavy', plate_carrier_3_medic='hud_icon_loot_armor_heavy',
  plate_carrier_3_stealth='hud_icon_loot_armor_heavy', plate_carrier_tempered='hud_icon_loot_armor_tempered'}
 G.DBRES={'SYNTHETICS','ELECTRONICS','CHEMICALS','METALS'} G.DBSHORT={'SYN','ELE','CHE','MET'}
 G.DBBANK={100000,250000,500000,1000000} G.DBITEMS={40,50,60,75} G.DBGUNS={12,17,22,27}
 G.DBUP={   -- what the next level costs
  {t='BANK',d='THE MOST CASH YOU CAN KEEP',v=G.DBBANK,c={{20000},{50000},{100000,{'folder_classified',1}}}},
  {t='ITEM STASH',d='PLACES FOR ITEMS',v=G.DBITEMS,c={{10000,{'electroniccomponents',2},{'jumper_cables',1}},{40000,{'harddrive',2},{'drill',2}},{100000,{'laptop',1},{'car_battery',2}}}},
  {t='WEAPON STASH',d='PLACES FOR WEAPONS',v=G.DBGUNS,c={{50000,{'blow_torch',2},{'thumb_drive',1}},{100000,{'butcher_cleaver',2},{'gunoil_ancient',1}},{200000,{'goldbar',1},{'gpu',1}}}},
  {t='OPERATOR RECOVERY',d='BUY-BACKS COST LESS',v={'0 %','-15 %','-30 %','-45 %'},c={{25000},{60000,{'jumper_cables',2}},{120000,{'gpu',1}}}}}   -- [dmzop] dmz_base.up[3]
 -- recipes: page, name, kind (B item / V vest), loot name or plates, resources, valuables, worth when sold
 G.DBCAT={'ARMOR AND PACKS','CONSUMABLES','LETHALS','TACTICALS','SUPPORT','INSURANCE','BLUEPRINTS'}
 G.DBREC={
  {1,'1-PLATE VEST','V',1,{25,0,0,25},{},500},{1,'2-PLATE VEST','V',2,{50,0,0,25},{{'drill',1}},1500},{1,'3-PLATE VEST','V',3,{50,0,0,75},{{'car_battery',1},{'blow_torch',1}},4000},
  {1,'TEMPERED VEST','B','plate_carrier_tempered',{100,0,0,100},{{'gunoil_ancient',1},{'butcher_cleaver',1}},6000},
  {1,'MEDIUM BACKPACK','B','backpack_medium',{50,0,0,0},{{'jumper_cables',1}},2000},{1,'LARGE BACKPACK','B','backpack_large',{100,0,0,50},{{'game_console',1},{'jumper_cables',1}},5000},
  {2,'SELF-REVIVE','B','self_revive',{0,0,60,0},{{'cephalexin',1}},2000},{2,'STIM','B','health_adrenaline',{0,15,15,0},{},200},{2,'ARMOR PLATE','B','armor_plate',{0,0,0,20},{},100},
  {2,'GAS MASK','B','equip_gasmask',{40,0,20,0},{},500},{2,'DURABLE GAS MASK','B','equip_gasmask_durable',{80,0,40,0},{},1000},
  {3,'FRAG GRENADE','B','offhand_frag',{0,0,15,15},{},200},{3,'SEMTEX','B','offhand_semtex',{0,0,15,15},{},200},{3,'MOLOTOV','B','offhand_molotov',{10,0,20,0},{},200},{3,'THERMITE','B','offhand_thermite',{0,0,20,20},{},250},
  {3,'C4','B','offhand_c4',{0,20,20,0},{},250},{3,'CLAYMORE','B','offhand_claymore',{0,15,0,20},{},250},{3,'THROWING KNIFE','B','offhand_throwingknife',{0,0,0,20},{},200},
  {4,'FLASH GRENADE','B','offhand_flash',{0,10,10,0},{},200},{4,'STUN GRENADE','B','offhand_concussion',{0,10,10,0},{},200},{4,'SMOKE GRENADE','B','offhand_smoke',{0,0,20,0},{},200},{4,'SNAPSHOT GRENADE','B','offhand_snapshot',{0,25,0,5},{},250},
  {5,'ARMOR BOX','B','super_armorbox',{0,0,0,40},{{'drill',1}},1200},{5,'MUNITIONS BOX','B','super_munitionsbox',{0,0,20,40},{{'blow_torch',1}},1200},{5,'TROPHY SYSTEM','B','offhand_trophysystem',{0,40,0,20},{{'electroniccomponents',1}},1200},
  {5,'DEPLOYABLE COVER','B','offhand_taccover',{0,0,0,60},{},800},{5,'DEAD SILENCE','B','super_deadsilence',{40,0,40,0},{{'cephalexin',1}},1200},{5,'UAV','B','killstreak_uav_mgl',{0,30,0,0},{{'thumb_drive',1}},2500},
  {5,'CLUSTER STRIKE','B','killstreak_clusterstrike_mgl',{0,40,40,0},{{'laptop',1}},3500},{5,'PRECISION AIRSTRIKE','B','killstreak_precision_airstrike_mgl',{0,40,0,40},{{'gpu',1}},4000},
  {6,'INSURANCE VOUCHER','Y','voucher',{60,60,0,0},{{'folder',1}},0}}   -- [insure] kind Y: not an item, it counts in cfg vou
 function G.dbVal(x) local r=type(x)=='table' and x.r or x r=type(r)=='string' and r:match('^valuable_(.+)$') return r and G.DBV[r] or nil,r end
 function G.dbK() local k=type(G.cfg)=='table' and type(G.cfg.dmz_stash)=='table' and G.cfg.dmz_stash.k or nil local t={} for i=1,9 do t[i]=type(k)=='table' and tonumber(k[i]) or 0 end return t end
 function G.dbMoney(v) local s=tostring(math.floor(v)) while true do local a,n=s:gsub('^(%d+)(%d%d%d)','%1,%2') s=a if n==0 then break end end return '$'..s end
 -- [pack] a medium (7 places) or large (9) backpack; in the loadout it is worn and takes no place of its own (Luka 2026-12-19:
 -- "backpacks should not get lost between round. So accommodate for larger backpacks also in every menu like stash")
 function G.dbPack(x) return x.t=='B' and (x.r=='backpack_large' and G.BAGSZ[2] or x.r=='backpack_medium' and G.BAGSZ[1]) or nil end
 function G.dbPackIcon(z) return z==G.BAGSZ[2] and 'hud_icon_loot_backpack_large' or 'hud_icon_loot_backpack_medium' end
 function G.dbPackName(z) return z==G.BAGSZ[2] and 'LARGE BACKPACK' or z==G.BAGSZ[1] and 'MEDIUM BACKPACK' or 'SMALL BACKPACK' end
 function G.dbCount() local g,b=0,0 for _,x in ipairs(G.stashItems()) do if x.l~=1 then if x.t=='G' then g=g+1 else b=b+1 end end end return g,b end
 function G.dbMax() local k=G.dbK() return G.DBGUNS[k[8]+1] or 12,G.DBITEMS[k[7]+1] or 40 end
 function G.dbHave(v) local n=0 for _,x in ipairs(G.stashItems()) do if x.t=='B' and x.l~=1 and x.r=='valuable_'..v then n=n+(tonumber(x.q) or 1) end end return n end
 function G.dbWorth(x)
  if x.t=='G' then return 1000 end if x.t=='V' then return ({500,1500,4000})[tonumber(x.p) or 1] or 500 end
  local v=G.dbVal(x) if v then return v[3] end
  for _,r in ipairs(G.DBREC) do if r[4]==x.r then return r[7] end end
  local r=tostring(x.r) return r:find('^plate_carrier_3') and 4000 or r:find('^plate_carrier') and 1500 or r:find('^super') and 1200 or r:find('^killstreak') and 2500 or 100
 end
 function G.dbIcon(r) if G.DBI[r] then return G.DBI[r] end local v=G.dbVal(r) return v and v[4] or nil end   -- the game's item table is empty in the menus: the icons are in DBI
 function G.dbSay(t,bad) G.dbNote=t G.dbNoteBad=bad G.dbNoteT=os.time() end
 function G.dbSend(t,say)
  if G.dbWait and os.time()-G.dbWait<2 and G.dbWaitSig==G.stashSig() then return end   -- the last one is not through yet
  G.dbSeq=(G.dbSeq or 0)+1 G.dbWait=os.time() G.dbWaitSig=G.stashSig()
  G.pending[#G.pending+1]='dmzx:'..os.time()..'_'..G.dbSeq..';'..t G.log[#G.log+1]='log:dmz base: '..t
  if say then G.dbSay(say) end
 end
 function G.dbRedraw() if G.playOverlay and G.playKind=='stash' and G.playParent then pcall(G.playOpen,G.playParent,'stash') end end
 -- what is missing for a price: cash, resources {4}, valuables {{name,n},..}; nil = it can be paid
 function G.dbShort(cash,res,vals)
  local k=G.dbK() if cash and k[1]<cash then return 'NOT ENOUGH CASH IN THE BANK' end
  for i=1,4 do if res and k[i+1]<res[i] then return 'NOT ENOUGH '..G.DBRES[i] end end
  for _,v in ipairs(vals or {}) do if G.dbHave(v[1])<v[2] then return G.DBV[v[1]][1]..' MISSING' end end
 end
 function G.dbPay(cash,res,vals)
  local t={} if cash and cash>0 then t[#t+1]='c-'..cash end
  if res then t[#t+1]='r'..(-res[1])..','..(-res[2])..','..(-res[3])..','..(-res[4]) end
  for _,v in ipairs(vals or {}) do t[#t+1]='tbrloot_valuable_'..v[1]..'*'..v[2] end return table.concat(t,';')
 end
 function G.dbGive(kind,ref,name) if kind=='V' then return 'gV*'..ref..'*none*none*'..name end
  local ic=G.dbIcon(ref) if type(ic)~='string' or ic=='' then ic='none' end return 'gB*1*brloot_'..ref..'*'..ic..'*'..name end
 -- [insure] insurance vouchers (Luka 2026-12-19: "the insured weapon slot should be removed and be switched out into an voucher so you
 -- can insure every weapon you already have, the voucher must be crafted or you get 2 every 24 hours"): one voucher insures one gun
 -- until it is lost once; then it lies in the stash again, without insurance (lab_offline.c / wzm_android.js, item field s)
 function G.dbVou() local v=type(G.cfg)=='table' and type(G.cfg.dmz_stash)=='table' and G.cfg.dmz_stash.vou or nil if type(v)~='table' then return 0,0,1 end return tonumber(v.n) or 0,tonumber(v.m) or 0,tonumber(v.d) or 0 end
 function G.dbVouIn() local _,m=G.dbVou() return m>=90 and math.floor((m+30)/60)..' H' or math.max(1,m)..' MIN' end
 function G.dbInsure(i,x)
  if G.dbVou()<1 then G.dbSay('NO VOUCHER LEFT: 2 MORE IN '..G.dbVouIn()..', OR PRINT ONE',true) G.dbRedraw() return end
  G.dbSend('y-1;s'..(i-1),string.upper(tostring(x.n))..' IS INSURED NOW') end
 -- the insured guns of this raid (item field l = 2): {{ref,name}}
 function G.dmzInsured()
  local L={} pcall(function() for _,x in ipairs(G.cfg.dmz_stash.items) do if x.t=='G' and tonumber(x.l)==2 then
   G.insRefs=G.insRefs or {} local w=tostring(x.w) if G.insRefs[w]==nil then local ok,b=pcall(G.modParse,w) G.insRefs[w]=ok and b and b.ref or false end
   L[#L+1]={G.insRefs[w],string.upper(tostring(x.n or ''))} end end end) return L end
 function G.dbRoom() local _,b=G.dbCount() local _,m=G.dbMax() return b<m end
 function G.dbCraft(r)
  local why=G.dbShort(nil,r[5],r[6]) or (r[3]~='Y' and not G.dbRoom() and 'THE ITEM STASH IS FULL') or nil
  if why then G.dbSay(why,true) G.dbRedraw() return end
  G.dbSend(G.dbPay(nil,r[5],r[6])..';'..(r[3]=='Y' and 'y1' or G.dbGive(r[3],r[4],r[2])),r[2]..' PRINTED')
 end
 function G.dbUpgrade(i)
  local u=G.DBUP[i] local c=u.c[G.dbK()[5+i]+1] if not c then return end local vals={} for j=2,#c do vals[#vals+1]=c[j] end
  local why=G.dbShort(c[1],nil,vals) if why then G.dbSay(why,true) G.dbRedraw() return end
  G.dbSend(G.dbPay(c[1],nil,vals)..';u'..(i-1),u.t..' UPGRADED')
 end
 -- the vendor: 6 valuables (4 times what they are worth) and 6 pieces of gear (5 times), other ones every day
 function G.dbVendor()
  local day=math.floor(os.time()/86400) if G.dbVenDay==day then return G.dbVen end
  local s=day%65521+7 local function rnd(n) s=(s*75+74)%65537 return s%n+1 end
  local A,B,L={}, {}, {} for k,v in pairs(G.DBV) do if v[2]>=1 and v[2]<=3 then A[#A+1]=k end end table.sort(A) for i,q in ipairs(G.DBREC) do if q[3]~='Y' then B[#B+1]=i end end
  for _=1,6 do local k=table.remove(A,rnd(#A)) local v=G.DBV[k] L[#L+1]={name=v[1],kind='B',ref='valuable_'..k,price=v[3]*4} end
  for _=1,6 do local r=G.DBREC[table.remove(B,rnd(#B))] L[#L+1]={name=r[2],kind=r[3],ref=r[4],price=r[7]*5} end
  G.dbVenDay=day G.dbVen=L return L
 end
 function G.dbBuy(v)
  local why=G.dbShort(v.price) or (not G.dbRoom() and 'THE ITEM STASH IS FULL') or nil if why then G.dbSay(why,true) G.dbRedraw() return end
  G.dbSend('c-'..v.price..';'..G.dbGive(v.kind,v.ref,v.name),v.name..' BOUGHT')
 end
 -- [bpvendor] weapon blueprints (Luka 2026-12-19: "the vendor should sell 1-3 random weapon blueprints. After buying one you will
 -- be able to craft it"): 1 to 3 of them every day, other ones the next; a bought one is in the 3D printer for good (stash file "P")
 G.DBBPQ={[0]=10000,12500,17500,25000,35000}   -- the price by rarity; one without a rarity costs 15000
 function G.dbBpKnown(id) local l=type(G.cfg)=='table' and type(G.cfg.dmz_stash)=='table' and G.cfg.dmz_stash.bps for _,v in ipairs(type(l)=='table' and l or {}) do if tonumber(v)==id then return true end end return false end
 function G.dbBpInfo(id)   -- {id, name, img, eng = engine weapon name, gun, cls, parts, price, res, vals}; nil = not usable (or the lists are not in yet)
  G.dbBpC=G.dbBpC or {} local c=G.dbBpC[id] if c~=nil then return c or nil end
  local guns=G.dbGuns() if #guns==0 then return end local r
  pcall(function()
   local t=WEAPON.GenerateWeaponTableFromID(0,id) local g for _,x in ipairs(guns) do if x.ref==t.weapon then g=x end end local v=tonumber(t.variantID) if not g or not v or v==0 then return end
   local n=WEAPON.GetLootWeaponName(0,id) if type(n)~='string' or n=='' or n:find('xhash',1,true) or n:find('_',1,true) or n:sub(1,1)=='@' then return end
   n=string.upper(n):gsub('[^%w %-%.]','') if n=='' or n==g.name then return end
   local img=WEAPON.GetLootVariantImageByID(id) if type(img)~='string' or img=='' or img=='white' or img=='ui_shared_transparent' or img:find('xhash',1,true) or img:sub(1,1)=='@' then return end
   local a={} for _,x in pairs(type(t.attachments)=='table' and t.attachments or {}) do if type(x)=='table' and type(x.ref)=='string' and x.ref~='' and x.ref~='none' then a[#a+1]=x.ref..'|'..(tonumber(x.variantID) or 0) end end table.sort(a)
   local e=t.weapon..'_mp' for _,x in ipairs(a) do e=e..'+'..x end e=e..'+loot'..v if #e>390 or e:find('[^%w_+|]') then return end
   local ok,q=pcall(LOOT.GetItemQualityWithID,LOOT.itemTypes.WEAPON,id) local small,big=g.cls=='pi',g.cls=='sn' or g.cls=='lm'
   r={id=id,name=n,img=img,eng=e,gun=g.name,cls=g.cls,parts=G.modCount(e),price=G.DBBPQ[ok and tonumber(q) or -1] or 15000,
    res=small and {30,0,0,50} or big and {80,40,0,120} or {60,20,0,100},vals=small and {} or {{'drill',1}}} end)
  G.dbBpC[id]=r or false return r end
 function G.dbBpOffer()
  local day=math.floor(os.time()/86400) if G.dbBpDay==day then return G.dbBpL end
  -- only blueprints this version has (the same list the Gunsmith shows); it comes a few seconds after the profile
  local set pcall(function() set=rawget(_G,'ProjectWZMLocalCustomization').blueprintIdSet() end) if type(set)~='table' or next(set)==nil then if (G.brTries or 0)<=30 then return {} end set=nil end
  local P={} for _,g in ipairs(G.dbGuns()) do if not g.bo6 then for _,id in ipairs(G.bcBps(g.ref)) do if not set or set[id] then P[#P+1]=id end end end end if #P==0 then return {} end table.sort(P)   -- [w452] no BO6 blueprints at the vendor yet
  local s=(day*31)%65521+11 local function rnd(n) s=(s*75+74)%65537 return s%n+1 end
  local n,L=rnd(3),{} for _=1,60 do if #L>=n or #P==0 then break end local b=G.dbBpInfo(table.remove(P,rnd(#P))) if b then L[#L+1]=b end end
  G.dbBpDay=day G.dbBpL=L G.log[#G.log+1]='log:dmz vendor: '..#L..' weapon blueprints of '..(#P+#L) return L end
 function G.dbBpBuy(b)
  local why=G.dbBpKnown(b.id) and 'YOU CAN PRINT THIS ONE ALREADY' or G.dbShort(b.price) if why then G.dbSay(why,true) G.dbRedraw() return end
  G.dbSend('c-'..b.price..';p'..b.id,b.name..' CAN NOW BE PRINTED') end
 function G.dbBpPrint(b)
  local n=G.dbCount() local m=G.dbMax() local why=not G.dbBpKnown(b.id) and 'BUY THE BLUEPRINT FIRST' or G.dbShort(nil,b.res,b.vals) or (n>=m and 'THE WEAPON STASH IS FULL') or nil
  if why then G.dbSay(why,true) G.dbRedraw() return end
  G.dbSend(G.dbPay(nil,b.res,b.vals)..';gG*1*'..b.eng:match('^[%w_]+')..'*none*'..b.name..';w-1*'..b.eng..'*'..b.name,b.name..' PRINTED') end
 -- orders (MW4's DMZ Orders): goals over all raids (g: 1 raids 2 extractions 3 cash 4 valuables brought home) or deliveries
 G.DBORD={{'FIRST WAY OUT',g=2,n=1,c=5000,r={{'B','self_revive','SELF-REVIVE'}}},{'POCKET MONEY',g=3,n=5000,c=5000,r={{'B','super_armorbox','ARMOR BOX'}}},
  {'FIELD MEDIC',d={{'cephalexin',2}},c=6000,r={{'B','health_adrenaline','STIM'}}},{'SCAVENGER',g=4,n=10,c=2000,r={{'B','valuable_drill','DRILL'},{'B','valuable_jumper_cables','JUMPER CABLES'}}},
  {'SPARE PARTS',d={{'electroniccomponents',2},{'drill',1}},c=5000,r={{'V',2,'2-PLATE VEST'}}},{'REGULAR',g=2,n=5,c=10000,r={{'B','backpack_medium','MEDIUM BACKPACK'}}},
  {'PAPER TRAIL',d={{'folder',2}},c=10000,r={{'B','killstreak_uav_mgl','UAV'}}},{'BIG EARNER',g=3,n=50000,c=10000,r={{'B','valuable_blow_torch','BLOW TORCH'},{'B','valuable_thumb_drive','THUMB DRIVE'}}},
  {'DATA THIEF',d={{'harddrive',2},{'thumb_drive',1}},c=25000,r={{'B','killstreak_clusterstrike_mgl','CLUSTER STRIKE'}}},{'VETERAN',g=2,n=15,c=25000,r={{'V',3,'3-PLATE VEST'}}},
  {'TOP SECRET',d={{'folder_classified',1},{'harddrive_encrypted',1}},c=50000,r={{'B','backpack_large','LARGE BACKPACK'}}},{'GOLD FEVER',d={{'goldbar',1}},c=75000,r={{'B','plate_carrier_tempered','TEMPERED VEST'}}}}
 function G.dbQ() local q=type(G.cfg)=='table' and type(G.cfg.dmz_stash)=='table' and G.cfg.dmz_stash.q or nil local t={} for i=1,5 do t[i]=type(q)=='table' and tonumber(q[i]) or 0 end return t end
 function G.dbOrdDone(i) return math.floor(G.dbQ()[5]/2^(i-1))%2==1 end
 function G.dbOrder(i)
  local q=G.DBORD[i] local k=G.dbK() if G.dbOrdDone(i) then return end
  local _,nb=G.dbCount() local _,mb=G.dbMax()
  local why=q.g and G.dbQ()[q.g]<q.n and 'NOT DONE YET' or G.dbShort(nil,nil,q.d) or (nb+#q.r>mb and 'THE ITEM STASH IS FULL') or (k[1]+q.c>(G.DBBANK[k[6]+1] or 0) and 'THE BANK HAS NO ROOM FOR THE REWARD') or nil
  if why then G.dbSay(why,true) G.dbRedraw() return end
  local t={'o'..(i-1),'c'..q.c} if q.d then t[#t+1]=G.dbPay(nil,nil,q.d) end for _,r in ipairs(q.r) do t[#t+1]=G.dbGive(r[1],r[2],r[3]) end
  G.dbSend(table.concat(t,';'),q[1]..' DONE: +'..G.dbMoney(q.c))
 end
 function G.dbSell(i,x)
  local w=G.dbWorth(x) local k=G.dbK() local m=G.DBBANK[k[6]+1] or 100000 if k[1]>=m then G.dbSay('THE BANK IS FULL',true) G.dbRedraw() return end
  G.dbSend('i'..(i-1)..'*'..x.t..(x.t=='B' and ('brloot_'..x.r..'*1') or '')..';c'..w,string.upper(tostring(x.n))..' SOLD FOR '..G.dbMoney(w))
 end
 function G.dbBreak(i,x)   -- any valuable: more resources the rarer it is
  local v=G.dbVal(x) if not v then G.dbSay('ONLY VALUABLES CAN BE BROKEN DOWN',true) G.dbRedraw() return end
  local r={0,0,0,0} r[v[5]]=20*(v[2]+1) G.dbSend('i'..(i-1)..'*Bbrloot_'..x.r..'*1;r'..table.concat(r,','),v[1]..': +'..r[v[5]]..' '..G.DBRES[v[5]])
 end
 -- [dmzop] the pictures of the DMZ pages stay loaded while the DMZ menu is open (Luka 2026-12-22: "when switching through the tabs and
 -- you get to stash they spawn in, they should always be visible"): the game loads a picture when it is first drawn, so all of them are
 -- drawn tiny and nearly invisible in the corner of the main menu, under the pages. All items, the own guns and the blueprints on sale;
 -- not the ~100 guns of GUNSMITH: with them the Retroid's menu had hitches
 function G.dbPreload(menu)
  local key=menu and G.stashSig() or '' G.dbPreN=(G.dbPreN or 0)+1 if menu and G.dbPreE and G.dbPreP==menu and G.dbPreK==key and G.dbPreN%60~=0 then return end G.dbPreK=key
  local set,l={},{} local function add(m) if type(m)=='string' and m~='' and m~='none' and not set[m] then set[m]=true l[#l+1]=m end end
  if menu then for _,x in ipairs(G.stashItems()) do local ok,m=pcall(G.dbItemPic,x) if ok then add(m) end end
   pcall(function() for _,x in ipairs(G.dbBpOffer()) do add(x.img) end end) for _,v in pairs(G.DBV) do add(v[4]) end for _,m in pairs(G.DBI) do add(m) end table.sort(l) end
  local sig=table.concat(l,',') if G.dbPreE and G.dbPreP==menu and G.dbPreS==sig then return end
  local old=G.dbPreE G.dbPreE,G.dbPreP,G.dbPreS=nil,menu,sig
  if menu then local h=LUI.UIElement.new() h:SetAnchorsAndPosition(0,0,0,0,0,0,0,0) menu:addElement(h) h:setPriority(-1000) G.dbPreE=h
   for i,m in ipairs(l) do G.uimg(h,m,-950+(i%40)*5,528+math.floor(i/40)*3,4,2,0.02) end end
  if old then pcall(function() old:RemoveFromParent() end) end
 end
 function G.dbTick()   -- in the menus: common junk is broken down by itself, as in MW4
  if not G.isDMZ() then G.dopMia=nil if G.dbPreE then pcall(G.dbPreload,nil) end return end local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end) if ig then return end
  do local d=G.dops() local k=d and type(d.last)=='table' and tonumber(d.last.k) or 0   -- [dmzop] back from a raid: the operators tab, once
   local top=G.tickTop or topMenu() local main=top and top.menu and (G.tickName or top.name)=='MainMenuMobile'
   if main and (G.tkN or 0)%5==0 then pcall(G.dbPreload,top.menu) end
   local function open(s) G.dbTab='ops' G.dbSel=G.dbSel or {} G.dbSel.ops=s G.playOpen(top.menu,'stash') end
   if main and d then pcall(G.dopLook,d,top) end
   local cr=d and type(d.cr)=='table' and d.cr or nil   -- [raidcrash] the game ended in the middle of the last raid (runtime/lab_offline.c): told once
   if main and cr and tonumber(cr.k)==1 and not G.dopCr and not G.playOverlay then G.dopCr=true G.dopSend('x0')
    if tonumber(cr.ok)==1 then G.dopMia=true G.dbSay('THE GAME CRASHED IN YOUR RAID: GEAR AND OPERATOR ARE BACK ('..tostring(cr.n)..' OF 3 TODAY)') open((tonumber(d.a) or 0)+1) else G.dopCrNo=true end end
   if main and k>0 and G.dopOpenK~=k and (G.dopSeen or 0)~=k then G.dopOpenK=k G.dopMia=true open((tonumber(d.last.s) or 0)+1) end
   -- (Luka 2026-12-21: "when entering the last operator you were using is Mia you should be directly brought onto the operator
   -- selection") entering DMZ with the active operator killed in action: the operators tab, once until DMZ is left
   local a=d and tonumber(d.a) local op=a and type(d.s)=='table' and d.s[a+1]
   if G.playKind=='section' and G.playOverlay then G.dopMia=nil end   -- the DMZ / WARZONE / MULTIPLAYER page: entering comes after it
   if main and not G.dopMia and op and tonumber(op.st)==3 and not G.playOverlay then G.dopMia=true G.dbSay(tostring(op.n)..(G.dopCrNo and ' IS LOST: THE GAME ENDED IN A RAID MORE THAN 3 TIMES TODAY' or ' IS MISSING IN ACTION: BUY THEM BACK OR PICK ANOTHER OPERATOR'),true) G.dopCrNo=nil open(a+1) end end
  for _,x in ipairs(G.stashItems()) do if x.t=='B' and x.l~=1 and x.r=='bunker_blueprints' then G.dbManual(x) return end end
  local r,t,any={0,0,0,0},{},{} for _,x in ipairs(G.stashItems()) do local v=G.dbVal(x) if v and v[2]==0 and x.l~=1 then any[x.r]=(any[x.r] or 0)+(tonumber(x.q) or 1) r[v[5]]=r[v[5]]+20*(tonumber(x.q) or 1) end end
  for k,n in pairs(any) do t[#t+1]='tbrloot_'..k..'*'..n end
  if #t>0 then local say={} for i=1,4 do if r[i]>0 then say[#say+1]='+'..r[i]..' '..G.DBRES[i] end end G.dbSend(table.concat(t,';')..';r'..table.concat(r,','),G.dbNews('JUNK BROKEN DOWN: '..table.concat(say,', '))) end
 end
 function G.stashSig() local t='' for _,x in ipairs(G.stashItems()) do t=t..tostring(x.t)..tostring(x.l)..tostring(x.n)..tostring(x.s)..tostring(x.q)..'|' end
  t=t..table.concat(G.dbK(),',')..table.concat(G.dbQ(),',') pcall(function() t=t..'M'..table.concat(G.cfg.dmz_stash.man,',') end)
  pcall(function() t=t..'P'..#G.cfg.dmz_stash.bps end)
  pcall(function() local d=G.cfg.dmz_ops t=t..'O'..d.a for _,x in ipairs(d.s) do t=t..x.st..','..x.xp..','..x.pick..','..#x.pk..','..x.bb..x.n..';' end t=t..(d.last and d.last.k or '') end)   -- [dmzop]
  local vn,vm=G.dbVou() return t..'Y'..vn..','..math.floor(vm/60) end
 function G.stashSummary()
  local g,v,b=0,nil,0 for _,x in ipairs(G.stashItems()) do if x.l==1 then if x.t=='G' then g=g+1 elseif x.t=='B' then if not G.dbPack(x) then b=b+1 end elseif x.t=='V' then v=tonumber(x.p) end end end
  return (g>0 and (g..(g==1 and ' GUN' or ' GUNS')) or 'SPAWN GUNS')..'  |  '..(v and (v..'-PLATE VEST') or 'NO VEST')..(b>0 and '  |  '..b..(b==1 and ' ITEM' or ' ITEMS') or '')
 end
 -- a gun's build: the primary of WARZONE loadout 1 (stats group 6) as built in the Gunsmith, as the engine's full weapon
 -- name "<root>_mp+<attachment>|<variation>+...+loot<variant>+camo|<name>" (bot_rarity.inc) and its name for the player
 function G.modWs() return PLAYER_DATA.IO(0,6).squadMembers.loadouts[0].weaponSetups[0] end
 function G.dmzIns(ws)
  local nm,show
  pcall(function()
   ws=ws or G.modWs()
   local w=ws.weapon:get() if type(w)~='string' or w=='' or w=='none' then return end
   local a={} for i=0,6 do pcall(function() local x=ws.attachmentSetup[i] local n=x.attachment:get() if type(n)=='string' and n~='' and n~='none' then a[#a+1]=n..'|'..(tonumber(x.variantID:get()) or 0) end end) end
   table.sort(a) nm=w..'_mp' for _,x in ipairs(a) do nm=nm..'+'..x end
   local v=0 pcall(function() v=tonumber(ws.variantID:get()) or 0 end) if v>0 then nm=nm..'+loot'..v end
   local cm pcall(function() cm=ws.camo:get() end) if type(cm)=='string' and cm~='' and cm~='none' then nm=nm..'+camo|'..cm end
   pcall(function() show=G.wsName(ws) end)
  end)
  return nm,string.upper(show or '')
 end
 function G.dmzInsTick()   -- in the menus, until the stash has its first gun: loadout 1's primary, insured ("dmzi:")
  if not G.isDMZ() then return end
  local now=os.time() if now==G.insT then return end G.insT=now
  local st=type(G.cfg)=='table' and type(G.cfg.dmz_stash)=='table' and G.cfg.dmz_stash if not st or type(st.vou)~='table' then return end
  local _,_,d=G.dbVou() if d~=0 or G.insFlow or G.modF or (st.back or '')~='' or now-(G.insSent or 0)<10 then return end
  local nm,show=G.dmzIns() if not nm then return end G.insSent=now G.log[#G.log+1]='log:dmz first gun: '..nm G.pending[#G.pending+1]='dmzi:'..nm..';'..(show or '')
 end
 -- ===== [gunmod] every gun in the stash can be changed, each new attachment costs cash (Luka 2026-12-19: "put the insured slot
 -- inside the weapon stash and make it possible to modify every gun but that cost money for each attachment just like mw4").
 -- The Gunsmith works on a loadout only, so MODIFY borrows the primary of WARZONE loadout 1: what was there is kept in the stash
 -- file ("dmzr:", cfg back), the stash gun goes on it, the Gunsmith opens ([insflow]); on the way back the new build is read, the
 -- loadout gets its own gun again and the STASH page shows the price. A gun's build is its engine name x.w:
 -- "<gun>_mp+<part>|<look>+...+loot<blueprint look>+camo|<name>"; a found gun has "#x4<name hash>" for names.
 function G.fnv(s)   -- the game's name hash (FNV-1a, 63 bits) as 16 hex digits
  local h={0x61ba,0x5ef9,0x817a,0x47f5}
  for i=1,#s do local c=s:byte(i) if c>=65 and c<=90 then c=c+32 elseif c==92 then c=47 end
   local lo=h[1]%256 local x,b=0,1 for _=1,8 do if lo%2~=c%2 then x=x+b end lo=math.floor(lo/2) c=math.floor(c/2) b=b*2 end h[1]=h[1]-h[1]%256+x
   local p={h[1]*0x1b3,h[2]*0x1b3,h[3]*0x1b3+h[1]*256,h[4]*0x1b3+h[2]*256} local q=0
   for k=1,4 do local v=p[k]+q h[k]=v%65536 q=math.floor(v/65536) end end
  return string.format('%04x%04x%04x%04x',h[4]%32768,h[3],h[2],h[1]) end
 function G.modParse(w)   -- -> {ref=, atts={{n,v}}, loot=, camo=}; n may still be a hash
  if type(w)~='string' or w=='' then return end local b={atts={},loot=0} local first=true
  for t in w:gmatch('[^+]+') do
   if first then first=false local h=t:match('^#x4(%x+)$') if h then for _,r in ipairs(G.bcGuns()) do if G.fnv(r..'_mp')==h then b.ref=r end end else b.ref=t:gsub('_mp$','') end
   elseif t:match('^loot%d+$') then b.loot=tonumber(t:sub(5)) elseif t:match('^camo|') then b.camo=t:sub(6)
   else local n,v=t:match('^([^|]+)|?(%d*)$') if n then b.atts[#b.atts+1]={n,tonumber(v) or 0} end end end
  return b.ref and b or nil end
 function G.modLoot(b)   -- the blueprint's loot number of a build
  if b.id then return b.id end b.id=0
  if b.loot>0 then for _,id in ipairs(G.bcBps(b.ref)) do local v pcall(function() for _,m in ipairs(WEAPON.allLootMods[b.ref]) do if tonumber(m.weaponData.lootID)==id then v=tonumber(m.variantData.variantID) end end end) if v==b.loot then b.id=id break end end end
  return b.id end
 function G.modPic(w)   -- the picture of a build
  G.modPics=G.modPics or {} local c=G.modPics[w] if c~=nil then return c or nil end
  local b=G.modParse(w) if not b then return end local id=G.modLoot(b) local m
  if id>0 then local ok,v=pcall(WEAPON.GetLootVariantImageByID,id) if ok and type(v)=='string' and v~='' and v~='white' and v~='ui_shared_transparent' and not v:find('xhash',1,true) and v:sub(1,1)~='@' then m=v end end
  m=m or G.wpic(b.ref) if m then G.modPics[w]=m end return m end
 function G.modCount(w) local n=0 for t in tostring(w or ''):gmatch('%+([^+]+)') do if not t:match('^loot%d+$') and not t:match('^camo|') and not G.bcRec(t) then n=n+1 end end return math.min(n,5) end
 -- the first attachment on a gun costs $1,000, every further one $500 more; what was on the gun before stays paid
 function G.modPrice(kept,new) local c=0 for j=kept+1,kept+new do c=c+500+500*j end return c end
 G.MODF={'weapon','lootItemID','variantID','camo'}
 function G.modRead(ws)   -- a weapon setup as text, to put it back exactly
  local t={} for i,k in ipairs(G.MODF) do local v pcall(function() v=ws[k]:get() end) t[i]=tostring(v==nil and '' or v) end
  for i=0,6 do local n,v pcall(function() n=ws.attachmentSetup[i].attachment:get() v=ws.attachmentSetup[i].variantID:get() end) t[#t+1]=tostring(n or 'none')..'|'..tostring(v or 0) end
  return table.concat(t,';') end
 function G.modWrite(ws,s)
  local t={} for x in (s..';'):gmatch('([^;]*);') do t[#t+1]=x end if #t<11 or t[1]=='' then return false end
  local wt=WEAPON.GenerateWeaponTableFromRef(t[1]) if type(wt)=='table' then pcall(WEAPON.EquipModification,ws,wt,0) end
  for i,k in ipairs(G.MODF) do if t[i]~='' then pcall(function() ws[k]:set((k=='weapon' or k=='camo') and t[i] or tonumber(t[i]) or 0) end) end end
  for i=0,6 do local n,v=t[5+i]:match('^([^|]*)|(%-?%d+)$') if n then pcall(function() ws.attachmentSetup[i].attachment:set(n) ws.attachmentSetup[i].variantID:set(tonumber(v)) end) end end
  return G.modRead(ws)==s end
 function G.modBuildOf(ws)   -- {ref=, atts={[name]=true}, n=, eng=, name=}
  local b={atts={},n=0} b.ref=ws.weapon:get() b.eng=G.dmzIns(ws) b.name=G.wsName(ws):gsub('[^%w %-%.]','')
  for i=0,6 do local n pcall(function() n=ws.attachmentSetup[i].attachment:get() end) if type(n)=='string' and n~='' and n~='none' and not G.bcRec(n) then b.atts[n]=true b.n=b.n+1 end end
  return b end
 function G.modDiff(f,b)   -- how many of its attachments are new, and the price
  local kept=0 if f.have and f.ref==b.ref then for n in pairs(b.atts) do if f.have[n] then kept=kept+1 end end end
  return b.n-kept,G.modPrice(kept,b.n-kept),kept end
 function G.modFind(m)   -- where a gun of the stash lies now
  for i,x in ipairs(G.stashItems()) do if x.t=='G' and x.w==m.w and x.n==m.n and x.l==m.l then return i end end end
 function G.modStart(i)   -- i = the item's place
  local st=type(G.cfg)=='table' and G.cfg.dmz_stash or {} local x=G.stashItems()[i] if not x then return end
  local b=G.modParse(x.w) local go=G.pcGear
  if not b then G.dbSay('TAKE THIS GUN INTO A RAID ONCE, THEN IT CAN BE CHANGED',true) G.dbRedraw() return end
  if not go or G.insFlow or G.modF then return end
  local ok,e=pcall(function()
   local ws=G.modWs() local back=G.modRead(ws) if (st.back or '')~='' then back=st.back end
   local f={w=x.w,n=x.n,l=x.l,ref=b.ref,b=b,back=back}
   G.pending[#G.pending+1]='dmzr:'..back
   local id=G.modLoot(b) local wt=id>0 and WEAPON.GenerateWeaponTableFromID(0,id) or WEAPON.GenerateWeaponTableFromRef(b.ref) if type(wt)~='table' then error('no weapon table') end
   if #b.atts>0 or id>0 then wt.attachments={} end WEAPON.EquipModification(ws,wt,0) f.have={}
   G.modF=f G.modRes=nil end)
  G.log[#G.log+1]='log:dmz modify '..tostring(x.n)..' ('..tostring(x.w)..')'..(ok and '' or (' error '..tostring(e)))
  if not ok then return end
  G.playClose() G.loWant=true G.insFlow={step='pick',n=0,smith=true}
  pcall(function() go:processEvent({name='button_action',controller=0,target=go}) end) end
 function G.modTick(name)
  local f=G.modF local st=type(G.cfg)=='table' and type(G.cfg.dmz_stash)=='table' and G.cfg.dmz_stash or nil
  if not f then   -- the game was closed in the middle of it: loadout 1 gets its gun back
   if st and (st.back or '')~='' and name=='MainMenuMobile' and not G.insFlow and not G.modBackT then G.modBackT=true local ok,e=pcall(G.modWrite,G.modWs(),st.back) G.log[#G.log+1]='log:dmz modify: loadout 1 restored after a restart '..tostring(ok and e) G.pending[#G.pending+1]='dmzr:' end
   return end
  if G.insFlow then
   if tostring(name):find('Gunsmith',1,true) and G.gsRoot and G.gsKind=='main' then
    local ws=G.modWs() local ref=ws.weapon:get()
    if not f.put and (ref~=f.ref or #G.bcAtts(ref)>0) then f.s=(f.s or 0)+1 if f.s>=8 then f.put=true
     if ref==f.ref and #f.b.atts>0 then local ok,e=pcall(function()   -- the parts of the stash gun, now that the game knows their names
      local id=G.modLoot(f.b) local by,a={},{} for _,n in ipairs(G.bcList(ref,id)) do by[G.fnv(n)]=n end
      local L={} for _,x in ipairs(f.b.atts) do local h=x[1]:match('^#x4(%x+)$') local n=h and by[h] or not h and x[1] if n and not G.bcRec(n) then L[#L+1]=n elseif not n then a[#a+1]=x[1] end end
      G.bcEquip(ws,{ref=ref,id=id,atts=L}) if f.b.camo then pcall(function() ws.camo:set(f.b.camo) end) end
      local d=G.modBuildOf(ws) f.have=d.atts f.eng0=d.eng
      G.log[#G.log+1]='log:dmz modify: '..d.n..' of '..#f.b.atts..' parts on'..(#a>0 and (', unknown '..table.concat(a,' ')) or '') end) if not ok then G.log[#G.log+1]='log:dmz modify parts error '..tostring(e) end
     elseif ref==f.ref then local d=G.modBuildOf(ws) f.have=d.atts f.eng0=d.eng end end end
    if f.put then local d=G.modBuildOf(ws) local n,c,k=G.modDiff(f,d) local cash=G.dbK()[1]
     G.modBar(f,n>0 and (n..(n==1 and ' NEW ATTACHMENT  ' or ' NEW ATTACHMENTS  ')..G.dbMoney(c)) or (d.n<5 and 'NEXT ATTACHMENT  '..G.dbMoney(G.modPrice(d.n,1)) or 'NOTHING TO PAY'),c>cash) end end
   return end
  -- back from the Gunsmith
  if name~='MainMenuMobile' then return end
  G.modF=nil local ok,e=pcall(function() local ws=G.modWs() local d=G.modBuildOf(ws) local n,c=G.modDiff(f,d)
   if f.put and d.eng and d.eng~=f.eng0 then G.modRes={w=f.w,n=f.n,l=f.l,eng=d.eng,name=d.name~='' and d.name or tostring(f.n),new=n,cost=c,atts=d.n,pic=G.wsPic(ws)} end end)
  local ok2,same=pcall(G.modWrite,G.modWs(),f.back) G.pending[#G.pending+1]='dmzr:'
  local m=G.modRes G.log[#G.log+1]='log:dmz modify done: '..(m and (m.new..' new attachments, $'..m.cost..', '..m.eng) or 'nothing changed')..'; loadout 1 restored '..tostring(ok2 and same)..(ok and '' or (' error '..tostring(e)))
  if m and m.cost==0 then G.modPay() else G.dbRedraw() end end
 function G.modBar(f,t,bad)   -- the price under the Gunsmith's top bar
  if f.txFor==G.gsRoot and f.tx==t then return end if f.el and f.txFor==G.gsRoot then pcall(function() f.el:RemoveFromParent() end) end
  f.txFor=G.gsRoot f.tx=t f.el=G.ut(G.gsRoot,t..'   |   BANK '..G.dbMoney(G.dbK()[1]),204,-440,700,30,22,'r',bad and G.UC.rd or G.UC.ye) end
 function G.modPay()
  local m=G.modRes if not m then return end local i=G.modFind(m) if not i then G.modRes=nil G.dbSay('THIS GUN IS NOT IN THE STASH ANY MORE',true) G.dbRedraw() return end
  local why=G.dbShort(m.cost) if why then G.dbSay(why,true) G.dbRedraw() return end
  G.modRes=nil G.dbWait=nil G.dbSend((m.cost>0 and 'c-'..m.cost..';' or '')..'w'..(i-1)..'*'..m.eng..'*'..m.name,m.name..(m.cost>0 and '  -'..G.dbMoney(m.cost) or ' SAVED')) G.dbRedraw() end
 -- [dmzop] the OPERATORS tab of the DMZ pages (Luka 2026-12-21, drafts approved: "they are looting good, implement them";
 -- simpler, a blend of MW4, MW2 and the WZM look): a slot list on the left, the selected operator in the middle (level, perks,
 -- loadout; after a raid what it earned; a perk to pick), what can be done on the right. Data: cfg.dmz_ops (dmz_operators.inc),
 -- commands "dmzo:<nonce>;<op>". The perks offered are the DMZ ones (done in the runtime / in the backpack's search).
 G.DOPK={{'dmz_fastlearner','FAST LEARNER','+25 % RAID XP'},{'dmz_scavenger','SCAVENGER PAY','+15 % CASH WHEN YOU EXTRACT'},
  {'dmz_plated','PLATED','THE VEST STARTS WITH ONE MORE PLATE'},{'dmz_quicksearch','QUICK SEARCH','CONTAINERS ARE SEARCHED TWICE AS FAST'}}
 G.DOPLV={'LEVEL 1','LEVEL 3','LEVEL 4','LEVEL 5'}
 function G.dopPerk(r) for _,p in ipairs(G.DOPK) do if p[1]==r then return p end end return {r,string.upper(tostring(r)),''} end
 function G.dops() local d=type(G.cfg)=='table' and G.cfg.dmz_ops or nil if type(d)=='table' and type(d.s)=='table' then G.dopsKeep=d return d end return G.dopsKeep end
 function G.dopHas(o,r) for _,p in ipairs(type(o)=='table' and type(o.pk)=='table' and o.pk or {}) do if p==r then return true end end return false end
 function G.dopRaid()   -- the operator in the raid now (or the active one)
  local d=G.dops() if not d then return end for _,o in ipairs(d.s) do if tonumber(o.st)==2 then return o end end return d.s[(tonumber(d.a) or 0)+1] end
 function G.dopSend(op,say) G.dopSeq=(G.dopSeq or 0)+1 G.pending[#G.pending+1]='dmzo:'..os.time()..'_'..G.dopSeq..';'..op G.log[#G.log+1]='log:dmz operators: '..op if say then G.dbSay(say) end end
 function G.dopCur()   -- the Warzone operator equipped now (OPERATORS page): ref, name
  local r,n pcall(function() r=PLAYER_DATA.IO(0,6).customizationSetup.operators[0]:get() end)
  pcall(function() n=LocalizeString(OPERATOR.GetName(r)) end)
  n=type(n)=='string' and string.upper((n:gsub('%^%d',''):gsub('[^%w%s%-]',''))) or '' if n=='' or n:find('XHASH',1,true) then n='OPERATOR' end
  return r and tostring(r) or '-',n end
 -- the slot's operator is the one you play as: set in the Warzone data groups like the OPERATORS page does; that page opens
 -- from an empty slot (G.dopPickS), and what was picked there is offered for recruiting (G.dopNew)
 function G.dopLook(d,top)
  if G.opRoot then return end
  if G.dopPickS then local r,n=G.dopCur() local s=G.dopPickS G.dopPickS=nil G.dopNew={r=r,n=n}
   G.dbTab='ops' G.dbSel=G.dbSel or {} G.dbSel.ops=s G.playOpen(top.menu,'stash') end
  local op=type(d.s)=='table' and d.s[(tonumber(d.a) or 0)+1] local r=op and tonumber(op.st)==1 and op.sk
  if r=='' and not G.dopAsk then local c,n=G.dopCur() if c~='-' then G.dopAsk=true G.dopSend('s'..(tonumber(d.a) or 0)..'*'..c..'*'..n) end end   -- a slot from an older stash
  if type(r)~='string' or r=='' or G.dopBad==r then return end
  local n=0 for _,g in ipairs({6,7}) do pcall(function() local c=PLAYER_DATA.IO(0,g).customizationSetup for i=0,1 do if c.operators[i]:get()~=r then c.operators[i]:set(r) n=n+1 end end end) end
  if n>0 then if (G.dopCur())~=r then G.dopBad=r end
   G.log[#G.log+1]='log:dmz operators: you play as '..r..(G.dopBad==r and ' NOT TAKEN' or '') pcall(G.sideScene) end end
 function G.dopOffer(s,o)   -- three perks it does not have, kept until it picks
  local key=s..':'..tostring(o.n)..':'..tostring(o.xp)..':'..#(o.pk or {}) G.dopOff=G.dopOff or {}
  local f=G.dopOff[s] if f and f.key==key then return f.l end
  local l={} for _,p in ipairs(G.DOPK) do if not G.dopHas(o,p[1]) then l[#l+1]=p end end
  for i=#l,2,-1 do local j=math.random(i) l[i],l[j]=l[j],l[i] end while #l>3 do table.remove(l) end
  G.dopOff[s]={key=key,l=l} return l end
 function G.dbOps(o,h)
  local C,ut,rect=G.UC,G.ut,G.urect local K=G.dbK() local d=G.dops()
  if not d then ut(o,'OPERATORS ARE LOADING',-460,0,960,30,24,'c',C.gr) return end
  local S=G.dbSel local act=(tonumber(d.a) or 0)+1
  local s=tonumber(S.ops) or act if not d.s[s] then s=act end G.dbOpsS=s local op=d.s[s] local st=tonumber(op.st) or 0
  local last=type(d.last)=='table' and d.last or {} local lk=tonumber(last.k) or 0
  local showLast=lk>0 and (G.dopSeen or 0)~=lk and (tonumber(last.s) or -1)+1==s
  local off=({0,15,30,45})[(K[9] or 0)+1] or 0
  -- left: the slots
  G.uhead(o,'ACTIVE DUTY',-904,-420,400,#d.s..' SLOTS')
  for i,x in ipairs(d.s) do local y=-384+(i-1)*104 local xs=tonumber(x.st) or 0 local on=i==s
   local tag,tc=({[0]='EMPTY',[1]='READY',[2]='IN A RAID',[3]='KILLED IN ACTION'})[xs] or '',({[0]=C.dim,[1]=C.gn,[2]=C.ye,[3]=C.rd})[xs] or C.gr
   if xs==1 and i==act then tag,tc='NEXT RAID',C.ye end
   rect(o,-904,y,400,92,on and C.wh or C.card,1) if i==act then rect(o,-904,y,6,92,C.ye,1) end
   ut(o,xs==0 and 'EMPTY SLOT' or tostring(x.n),-880,y+14,250,38,32,'l',on and 723466 or (xs==0 and C.dim or C.wh))
   ut(o,xs==0 and 'SLOT '..i or 'LEVEL '..tostring(x.lv),-880,y+54,250,24,19,'l',on and 5263440 or C.gr)
   ut(o,tag,-700,y+34,180,26,19,'r',on and (xs==3 and 12595240 or 723466) or tc)
   if tonumber(x.pick or 0)>0 and xs==1 then ut(o,'NEW PERK',-700,y+58,180,22,16,'r',on and 5263440 or C.ye) end
   h.hit(o,'WZMOps'..i,-904,y,400,92,function() if S.ops==i then return end G.dopDis=nil S.ops=i G.dbRedraw() end) end
  ut(o,'BUY-BACK DISCOUNT '..off..' %  |  STASH > UPGRADES',-904,-60,400,24,18,'l',C.gr)
  -- middle
  local X,W=-460,960
  local function lvl(y,x) local lv=tonumber(x.lv) or 1 rect(o,X,y,64,64,C.ye,1) ut(o,lv,X,y+10,64,44,36,'c',723466)
   local lo,hi,xp=tonumber(x.lo) or 0,tonumber(x.hi) or 0,tonumber(x.xp) or 0
   ut(o,hi>0 and ('LEVEL '..lv) or 'LEVEL '..lv..'  |  MAX',X+84,y+2,400,26,21,'l',C.wh)
   if hi>0 then ut(o,G.dbMoney(xp-lo):sub(2)..' / '..G.dbMoney(hi-lo):sub(2)..' XP',X+84,y+2,W-84,26,21,'r',C.gr) end
   rect(o,X+84,y+42,W-84,8,C.line,1) local f=hi>lo and math.max(0,math.min(1,(xp-lo)/(hi-lo))) or 1 if f>0 then rect(o,X+84,y+42,(W-84)*f,8,C.ye,1) end end
  local function perks(y,x) G.uhead(o,'PERKS',X,y,W,#(x.pk or {})..' / 4') y=y+38
   for k=1,4 do local px=X+(k-1)*243 local p=x.pk and x.pk[k] local open=k<=(tonumber(x.places) or 0)
    rect(o,px,y,231,110,C.card,p and 1 or 0.5)
    if p then local q=G.dopPerk(p) rect(o,px,y,231,4,C.ye,1) ut(o,q[2],px+16,y+22,205,30,24,'l',C.wh) G.uwrap(o,q[3],px+16,y+56,205,24,16,C.gr)
    else ut(o,open and 'PICK ONE' or 'OPENS AT '..G.DOPLV[k],px,y+42,231,26,19,'c',open and C.ye or C.dim) end end end
  local function kept()   -- {slot name, item name, tag, tag colour}
   local l,g={},0
   if s==act then for _,x in ipairs(G.stashItems()) do if x.l==1 then
     if x.t=='G' then g=g+1 l[#l+1]={g==1 and 'PRIMARY' or 'SECONDARY',string.upper(tostring(x.n or '')),tonumber(x.s)==1 and 'INSURED' or 'CONTRABAND',tonumber(x.s)==1 and C.bl or C.rd}
     elseif x.t=='V' then l[#l+1]={'VEST',(tonumber(x.p) or 1)..'-PLATE VEST'} elseif G.dbPack(x) then l[#l+1]={'BACKPACK',G.dbPackName(G.dbPack(x))} end end end
   else for _,x in ipairs(op.kp or {}) do
     if x.t=='G' then g=g+1 l[#l+1]={g==1 and 'PRIMARY' or 'SECONDARY',string.upper(tostring(x.n or '')),tonumber(x.s)==1 and 'INSURED' or 'CONTRABAND',tonumber(x.s)==1 and C.bl or C.rd}
     elseif x.t=='V' then l[#l+1]={'VEST',(tonumber(x.q) or 1)..'-PLATE VEST'} end end end
   return l end
  local pickL=nil
  local function cards(y)   -- the perk to pick: three cards
   pickL=G.dopOffer(s,op) local full=#(op.pk or {})>=(tonumber(op.places) or 0)
   G.uhead(o,full and 'LEVEL '..tostring(op.lv)..'  |  SWAP A PERK' or 'LEVEL '..tostring(op.lv)..'  |  PICK A PERK',X,y,W) y=y+38
   for k,p in ipairs(pickL) do local px=X+(k-1)*324 local on=G.dopPick==p[1]
    rect(o,px,y,312,190,C.card,1) rect(o,px,y,312,4,C.ye,1) ut(o,p[2],px,y+40,312,36,30,'c',C.wh) ut(o,'DMZ PERK',px,y+82,312,22,17,'c',C.gr) G.uwrap(o,p[3],px+20,y+116,272,30,18,C.gr)
    if on then h.sel(px,y,312,190,'WZMOpsPk'..k) end
    h.hit(o,'WZMOpsPk'..k,px,y,312,190,function() if G.dopPick==p[1] and not full then G.dopSend('p'..(s-1)..'*'..p[1]..'*-1',p[2]..' TAKEN') G.dopPick=nil return end G.dopPick=p[1] G.dbRedraw() end) end end
  if showLast then   -- after the raid: what it earned
   local ok=tonumber(last.ok)==1
   ut(o,ok and 'EXTRACTED' or 'KILLED IN ACTION',X,-430,W,64,56,'l',ok and C.ye or C.rd) ut(o,tostring(op.n),X,-366,W,26,21,'l',C.gr)
   local y=-330 local g,p,c,v=tonumber(last.g) or 0,tonumber(last.p) or 0,tonumber(last.c) or 0,tonumber(last.v) or 0
   for _,r in ipairs({{'GRUNTS  x'..g,g*150},{'OPERATORS  x'..p,p*500},{'CONTAINERS  x'..c,c*25},{'VALUABLES  x'..v,v*50},{'EXTRACTION',ok and 1000 or 0}}) do
    y=G.urow(o,r[1],G.dbMoney(r[2]):sub(2),X,y,W) end
   local x=tonumber(last.x) or 0 local b=x-(g*150+p*500+c*25+v*50+(ok and 1000 or 0)) if b>0 then y=G.urow(o,'FAST LEARNER',G.dbMoney(b):sub(2),X,y,W) end
   ut(o,'TOTAL',X,y+12,400,34,28,'l',C.ye) ut(o,'+'..G.dbMoney(x):sub(2)..' XP',X,y+12,W,34,28,'r',C.ye) y=y+60
   lvl(y,op) y=y+84
   if st==1 and tonumber(op.pick or 0)>0 then cards(y) end
  elseif st==0 then
   local _,nm=G.dopCur() if G.dopNew then nm=G.dopNew.n end
   ut(o,'EMPTY SLOT',X,-430,W,80,72,'l',C.dim)
   ut(o,'RECRUIT AN OPERATOR: THEY START AT LEVEL 1 WITH NO PERKS AND AN EMPTY LOADOUT.',X,-330,W,26,21,'l',C.gr)
   ut(o,'YOUR CHOICE: '..nm,X,-280,W,30,25,'l',C.wh)
   ut(o,'WANT SOMEONE ELSE? USE CHOOSE ANOTHER OPERATOR.',X,-240,W,26,21,'l',C.gr)
  else
   ut(o,tostring(op.n),X,-430,W,80,72,'l',st==3 and C.gr or C.wh)
   if st==3 then ut(o,'KILLED IN ACTION',X,-344,W,30,25,'l',C.rd) else lvl(-344,op) end
   if st==3 then ut(o,'LEVEL '..tostring(op.lv)..' AND '..#(op.pk or {})..' PERKS STAY IF YOU BUY THEM BACK. THE LOADOUT IS LOST.',X,-300,W,26,21,'l',C.gr)
    if (K[1] or 0)<(tonumber(op.price) or 0) then ut(o,'NOT ENOUGH CASH? SEND ANOTHER OPERATOR, OR DISMISS THIS ONE AND RECRUIT A NEW ONE FOR FREE.',X,-274,W,22,18,'l',C.ye) end end
   perks(-250,op)
   if st==1 and tonumber(op.pick or 0)>0 then cards(-60)
   else G.uhead(o,'LOADOUT',X,-60,W,s==act and 'IN YOUR STASH: STASH TAB' or 'KEPT IN THIS SLOT') local y=-24 local l=kept()
    if #l==0 then ut(o,st==3 and 'LOST IN THE RAID' or 'NOTHING YET',X,y+14,W,26,21,'l',C.dim) end
    for _,r in ipairs(l) do y=G.urow(o,r[1],r[2],X,y,W,r[4] or C.wh) if r[3] then ut(o,r[3],X,y-37,W-260,26,19,'r',r[4]) end end end
  end
  -- right: what can be done
  local cash=K[1] or 0
  if G.dopDis==s then
   h.panel('DISMISS '..tostring(op.n)..'?','ALL THEY CARRY IS LOST')
   if s==act then h.prow('LOADOUT','GONE',C.rd) else h.prow('KEPT ITEMS',#(op.kp or {})..'  GONE',C.rd) end
   h.prow('LEVEL '..tostring(op.lv)..', '..#(op.pk or {})..' PERKS','RESET',C.rd)
   h.pbtn('WZMDbKeep','CANCEL',false,function() G.dopDis=nil G.dbRedraw() end)
   h.pbtn('WZMDbAct','YES, DISMISS',true,function() G.dopDis=nil G.dopSend('d'..(s-1),tostring(op.n)..' DISMISSED') end)
  elseif showLast then
   h.panel(tostring(op.n),'AFTER THE RAID')
   h.prow('XP','+'..G.dbMoney(tonumber(last.x) or 0):sub(2)) h.prow('LEVEL',tostring(last.l0)..'  >  '..tostring(last.l1))
   if st==1 and tonumber(op.pick or 0)>0 then local p=G.dopPick and G.dopPerk(G.dopPick) local full=#(op.pk or {})>=(tonumber(op.places) or 0)
    if p and full then for k,q in ipairs(op.pk or {}) do h.pbtn('WZMDbSw'..k,'REPLACE '..G.dopPerk(q)[2],false,function() G.dopSend('p'..(s-1)..'*'..p[1]..'*'..(k-1),p[2]..' TAKEN') G.dopPick=nil end) end
    elseif p then h.pbtn('WZMDbAct','TAKE '..p[2],true,function() G.dopSend('p'..(s-1)..'*'..p[1]..'*-1',p[2]..' TAKEN') G.dopPick=nil end) end end
   h.pbtn('WZMDbNext',tonumber(op.pick or 0)>0 and st==1 and 'PICK LATER' or 'CONTINUE',not (st==1 and tonumber(op.pick or 0)>0),function() G.dopSeen=lk G.dopPick=nil G.dbRedraw() end)
  elseif st==0 then
   local ref,nm=G.dopCur() if G.dopNew then ref,nm=G.dopNew.r,G.dopNew.n end h.panel('SLOT '..s,'EMPTY')
   h.pbtn('WZMDbLook','CHOOSE ANOTHER OPERATOR',false,function() local t=G.tickTop if t and t.menu then G.dopPickS=s G.opOpen(t.menu) end end)
   h.pbtn('WZMDbAct','RECRUIT '..nm,true,function() G.dopNew=nil G.dopSend('r'..(s-1)..'*'..ref..'*'..nm,nm..' RECRUITED') end)
  elseif st==2 then h.panel(tostring(op.n),'IN A RAID')
  elseif st==3 then local p=tonumber(op.price) or 0 local bb=tonumber(op.bb) or 0
   local base=math.min(50000,5000*2^bb) local nxt=math.min(50000,5000*2^(bb+1))*(100-off)/100
   h.panel(tostring(op.n),'KILLED IN ACTION')
   h.prow('BUY BACK',G.dbMoney(p),cash>=p and C.gn or C.rd) if off>0 then h.prow('WITHOUT RECOVERY',G.dbMoney(base)) end
   h.prow('NEXT BUY-BACK',G.dbMoney(math.floor(nxt/100+0.5)*100)) h.prow('HIGHEST PRICE','$50,000') h.prow('IN YOUR BANK',G.dbMoney(cash))
   h.pbtn('WZMDbDis','DISMISS',false,function() G.dopDis=s G.dbRedraw() end)
   h.pbtn('WZMDbAct',cash>=p and 'BUY BACK  '..G.dbMoney(p) or 'NOT ENOUGH CASH',cash>=p,function() G.dopSend('b'..(s-1),tostring(op.n)..' IS BACK') end)
  else local pk=tonumber(op.pick or 0)>0
   h.panel(tostring(op.n),s==act and 'GOES IN THE NEXT RAID' or 'READY')
   h.prow('LEVEL',tostring(op.lv)) h.prow('PERKS',#(op.pk or {})..' / 4')
   local p=pk and G.dopPick and G.dopPerk(G.dopPick) local full=#(op.pk or {})>=(tonumber(op.places) or 0)
   h.pbtn('WZMDbDis','DISMISS',false,function() G.dopDis=s G.dbRedraw() end)
   if s==act then h.pbtn('WZMDbEdit','EDIT LOADOUT',not p,function() G.dbGo('stash') end)
   else h.pbtn('WZMDbAct2','SEND ON THE NEXT RAID',not p,function() G.dopSend('a'..(s-1),tostring(op.n)..' GOES IN THE NEXT RAID') end) end
   if p and full then for k,q in ipairs(op.pk or {}) do h.pbtn('WZMDbSw'..k,'REPLACE '..G.dopPerk(q)[2],false,function() G.dopSend('p'..(s-1)..'*'..p[1]..'*'..(k-1),p[2]..' TAKEN') G.dopPick=nil end) end
   elseif p then h.pbtn('WZMDbAct','TAKE '..p[2],true,function() G.dopSend('p'..(s-1)..'*'..p[1]..'*-1',p[2]..' TAKEN') G.dopPick=nil end) end
  end
 end
 -- the DMZ pages [ui2]: STASH, 3D PRINTER, VENDOR, ORDERS, UPGRADES. A click selects (G.dbSel[page]); a second click on the
 -- same tile does the yellow button, except where money goes out (vendor, upgrades).
 G.DBTABS={{'stash','STASH'},{'ops','OPERATORS'},{'gun','GUNSMITH'},{'craft','3D PRINTER'},{'vendor','VENDOR'},{'ord','ORDERS'},{'up','UPGRADES'}}
 -- [dmztabs] the top bar inside DMZ is the same on every page (Luka 2026-12-22: "up here all tabs should be displayed", "inside
 -- dmz"): PLAY, STASH, OPERATORS, GUNSMITH, 3D PRINTER, VENDOR, ORDERS, UPGRADES, BARRACKS.
 G.DMZT={{'play','PLAY'},{'stash','STASH'},{'ops','OPERATORS'}} for _,t in ipairs(G.DBTABS) do if t[1]~='stash' and t[1]~='ops' then G.DMZT[#G.DMZT+1]=t end end G.DMZT[#G.DMZT+1]={'bk','BARRACKS'}
 function G.dmzTab(i)
  local id=G.DMZT[i] and G.DMZT[i][1] if not id then return end
  if id~='play' and id~='bk' then
   if G.playOverlay and G.playKind=='stash' then G.dbGo(id) return end
   if G.opRoot then pcall(G.opClose) end if G.bkRoot then pcall(G.bkClose) end G.dbTab=id G.playOpen(G.pcFor,'stash') return end
  if G.opRoot then pcall(G.opClose) end if G.bkRoot then pcall(G.bkClose) end G.playClose()
  if id=='bk' then G.bkOpen(G.pcFor) end end
 function G.dmzTabs(cur) local t={} for i,x in ipairs(G.DMZT) do t[i]={x[2],i~=cur and function() G.dmzTab(i) end or nil} end return t end
 function G.dbGo(t) G.dbTab=t G.navFocus.play=nil G.dbRedraw() end
 -- [manual] weapon manuals as in MW4's DMZ (Luka 2026-12-19: "can we add weapon receipts into dmz just like mw4"): a manual is
 -- found in chests and takes a backpack place; brought home it unlocks one more gun for good (and pays $5,000), which can then
 -- be bought here as often as you like. The stash file keeps the numbers in this list: only ever add at the end.
 G.DBMAN={'jup_jp34_ar_balpha27','jup_jp05_ar_foxtrot2000','iw9_ar_mcbravo','jup_jp08_ar_qbravo97','jup_cp06_ar_falpha','iw9_ar_fecho',
  'jup_jp01_ar_golf36','iw9_ar_acharlie300','iw9_ar_akilo105','iw9_ar_akilo','iw9_ar_akilo74','iw9_ar_kilo53',
  'iw9_ar_golf3','iw9_ar_mcharlie','iw9_ar_ralpha','iw9_ar_mike16','iw9_ar_mike4','jup_jp19_ar_acharlie',
  'jup_jp02_ar_bromeo805','jup_jp25_ar_talpha95','iw9_ar_augolf','jup_jp44_ar_stango44','jup_jp36_ar_anov94','iw9_ar_scharlie',
  'iw9_ar_schotel','iw9_ar_helima','iw9_ar_malima','jup_cp01_sm_coscar635','iw9_sm_mpapax','iw9_sm_victor',
  'iw9_sm_alpha57','jup_jp03_sm_pmike','iw9_sm_acharlie45','iw9_sm_acharlie9','iw9_sm_sdelta','iw9_sm_mpapa5',
  'iw9_sm_beta','iw9_sm_apapa','iw9_sm_papa90','jup_jp25_sm_talpham','jup_jp02_sm_scharlie3','jup_jp41_sm_kpappa50',
  'jup_jp04_sm_umike','jup_jp04_sm_lwhiskey','iw9_sm_aviktor','iw9_sm_mpapa7','jup_jp07_sm_uzulup','jup_jp07_sm_uzulu',
  'iw9_sh_mbravo','iw9_sh_mviktor','iw9_sh_mike1014','jup_jp09_sh_oromeo12','iw9_sh_vecho','iw9_sh_charlie725',
  'iw9_sh_tsierra12','jup_jp38_sh_spapa12','jup_cp01_sh_aromeo410','iw9_lm_foxtrot','jup_cp15_lm_mkilo3','jup_jp08_lm_qbravo95lsw',
  'iw9_lm_ahotel','jup_jp01_lm_mgolf36','jup_jp28_lm_rpapa20','jup_jp06_lm_pkilop','iw9_lm_slima','iw9_lm_kilo21',
  'iw9_lm_rkilo','iw9_lm_ngolf7','jup_cp05_lm_halpha','jup_jp20_lm_evictor','jup_cp08_br_xmike5','iw9_br_ngsierra',
  'jup_jp40_br_hcharlie36','iw9_br_msecho','jup_jp02_br_bromeo2','jup_jp19_br_acharlie450','iw9_br_soscar14','jup_jp03_br_aromeo200',
  'iw9_dm_crossbow','jup_jp01_dm_slima8','iw9_dm_mike14','jup_jp37_dm_kappa98','jup_jp13_dm_svictork','iw9_dm_la700',
  'iw9_dm_pgolf1','iw9_dm_sbeta','jup_jp19_dm_acharlied','jup_jp02_dm_bromeop','iw9_dm_sa700','iw9_dm_mike24',
  'iw9_dm_xmike2010','iw9_dm_scromeo','iw9_dm_stango25','jup_jp31_dm_compound','iw9_sn_walpha','iw9_sn_india',
  'jup_jp17_sn_hsierra','jup_jp13_sn_svictor','jup_jp36_sn_boscar','iw9_sn_mromeo','jup_jp35_sn_moscar','iw9_sn_limax',
  'iw9_sn_alpha50','jup_jp10_sn_cdelta50','iw9_pi_decho','iw9_pi_mike2011','iw9_pi_swhiskey','jup_cp24_pi_glima21',
  'jup_jp32_pi_mpapa9','iw9_pi_tango9','iw9_pi_dechoauto','iw9_pi_papa220','jup_jp12_pi_mike93','jup_jp14_pi_rsierra12',
  'jup_jp07_pi_uzulum','iw9_pi_golf17','iw9_pi_golf18'}   -- the place in this list is saved in the stash file: only ever add at the end (128 at most)
 G.DBGCLS={{'ar','ASSAULT RIFLES',6000},{'sm','SMGS',3000},{'sh','SHOTGUNS',4000},{'lm','LMGS',8000},{'br','BATTLE RIFLES',6500},{'dm','MARKSMAN',7000},{'sn','SNIPERS',15000},{'pi','PISTOLS',1500}}
 G.DBGFREE={iw9_ar_mike4=true,iw9_sm_mpapa5=true,iw9_pi_golf17=true}   -- known from the start, without a manual
 function G.dbGuns()   -- {i=number, ref, name, img, cls, price}, by class; only guns this version has
  if G.dbGunL then return G.dbGunL end local all=G.wListAll and G.wListAll() or {} if #all==0 then return {} end
  local by,L={},{} for _,w in ipairs(all) do by[w.ref]=w end
  for i,r in ipairs(G.DBMAN) do local w=by[r] if w then for _,c in ipairs(G.DBGCLS) do if c[1]==w.cls then L[#L+1]={i=i,ref=r,name=w.name,img=w.img,cls=w.cls,price=c[3]} end end end end
  -- [w452] the BO6 guns (t10_*), only when the game has them (BO6 GUNS ON and the files there; otherwise wListAll has none):
  -- known from the start, no manual (the save keeps 128 manual bits, 117 are MWII's), i past the manual list, bo6=true.
  -- A bought one is a stash gun like any other (lab_offline.c dmz_set_locked locks it while the guns are off).
  local nb=0 for _,w in ipairs(all) do if w.ref:sub(1,4)=='t10_' then for _,c in ipairs(G.DBGCLS) do if c[1]==w.cls then nb=nb+1
   L[#L+1]={i=#G.DBMAN+nb,ref=w.ref,name=w.name,img=w.img,cls=w.cls,price=c[3],bo6=true} end end end end
  G.dbGunL=L return L end
 function G.dbKnown(i) if G.DBGFREE[G.DBMAN[i]] or i>#G.DBMAN then return true end
  local m=type(G.cfg)=='table' and type(G.cfg.dmz_stash)=='table' and G.cfg.dmz_stash.man or nil i=i-1 local v=type(m)=='table' and tonumber(m[math.floor(i/32)+1]) or 0 return math.floor(v/2^(i%32))%2==1 end
 -- news that come right after each other (back from a raid: manuals, junk) are shown together
 function G.dbNews(t) local now=os.time() if not G.dbNewsL or now-(G.dbNewsT or 0)>20 then G.dbNewsL={} end G.dbNewsT=now G.dbNewsL[#G.dbNewsL+1]=t while #G.dbNewsL>2 do table.remove(G.dbNewsL,1) end G.dbNewsP=table.concat(G.dbNewsL,'     ') return G.dbNewsP end
 function G.dbManual(x)   -- a manual lies in the stash: it is read at once
  local open={} for _,g in ipairs(G.dbGuns()) do if not G.dbKnown(g.i) then open[#open+1]=g end end
  local t='t'..'brloot_'..x.r..'*1;c5000' if #open==0 then if #G.dbGuns()>0 then G.dbSend(t,'WEAPON MANUAL SOLD FOR $5,000: YOU KNOW EVERY GUN') end return end
  local g=open[math.random(#open)] G.dbSend(t..';m'..(g.i-1),G.dbNews('WEAPON MANUAL: '..g.name..' CAN NOW BE BOUGHT IN THE GUNSMITH')) end
 -- only the manual unlocks a gun, bringing the gun itself home does not (Luka 2026-12-19)
 function G.dbGunBuy(g)
  local n=G.dbCount() local m=G.dbMax() local why=not G.dbKnown(g.i) and 'BRING ITS MANUAL HOME FIRST' or G.dbShort(g.price) or (n>=m and 'THE WEAPON STASH IS FULL') or nil
  if why then G.dbSay(why,true) G.dbRedraw() return end
  G.dbSend('c-'..g.price..';gG*1*'..g.ref..'_mp*none*'..g.name,g.name..' BOUGHT') end
 function G.dbStep(d) local n=2 for i,t in ipairs(G.DMZT) do if t[1]==(G.dbTab or 'stash') then n=i end end G.dmzTab(n+d) end
 function G.dbItemSig(x) return tostring(x.t)..tostring(x.r)..tostring(x.n)..tostring(x.p)..tostring(x.w) end
 function G.dbItemPic(x) if x.r=='bunker_blueprints' then return 'hud_icon_loot_planning_sheet' end if x.t=='G' then return (x.w and x.w~='' and G.modPic(x.w)) or G.wpicName(x.n),true end
  if x.t=='V' then return tonumber(x.p)==3 and 'hud_icon_loot_armor_heavy' or 'hud_icon_loot_armor_medium' end return x.r and G.DBI[x.r] or x.m end
 function G.dbRecPic(r) return r[3]=='V' and (r[4]==3 and 'hud_icon_loot_armor_heavy' or 'hud_icon_loot_armor_medium') or r[3]=='Y' and G.DBV.folder_classified[4] or G.dbIcon(r[4]) end
 function G.stashPage(o)
  local C,ut=G.UC,G.ut local items=G.stashItems() G.stashPageSig=G.stashSig() G.uScr=nil
  local function hit2(p,id,x,y,w,h,act) return G.uhit(p,id,x,y,w,h,function() G.navFocus.play=id act() end) end   -- [dbnav] a click takes the focus along
  G.dbSelId=nil G.dbMain=nil G.dbFocSig2=nil
  local K=G.dbK() local ng,nb=G.dbCount() local mg,mb=G.dbMax() local tab=G.dbTab or 'stash' G.dbSel=G.dbSel or {}
  local bm=G.DBBANK[K[6]+1] or 100000
  local function move(i) G.pending[#G.pending+1]='dmzl:'..(i-1) G.log[#G.log+1]='log:dmz stash: move item '..(i-1) end
  local cur=2 for i,t in ipairs(G.DMZT) do if t[1]==tab then cur=i end end
  G.ubar(o,'DMZ',function() G.playClose() end,G.dmzTabs(cur),cur)
  for i=1,4 do local x=384+(i-1)*90 ut(o,K[i+1],x,-511,46,28,21,'r',C.wh) ut(o,G.DBSHORT[i],x+50,-507,40,22,16,'l',C.gr) end
  ut(o,G.dbMoney(K[1]),744,-515,160,36,28,'r',K[1]>=bm and C.rd or C.wh)
  local function pick(v) G.dbSel[tab]=v G.dbRedraw() end
  -- the panel on the right: title, a line under it, picture, rows; buttons from the bottom up
  local PX,PW=544,360 local py
  G.uhead(o,'SELECTED',PX,-420,PW) rect(o,PX,-384,PW,868,C.card,1)
  local function panel(title,sub,pic,gun)
   ut(o,title,PX+24,-364,PW-40,42,#tostring(title)>17 and 25 or 34,'l',C.wh) ut(o,sub,PX+24,-320,PW-40,26,20,'l',C.gr) py=-276
   if pic then if gun then G.uimg(o,pic,PX+20,-284,320,160) else G.uimg(o,pic,PX+105,-282,150,150) end py=-110 end end
  local function prow(a,b,c) py=G.urow(o,a,b,PX+24,py,PW-48,c) end
  local bn=0 local function pbtn(id,label,yellow,act) ut(o,'',0,0,1,1,10) if yellow then G.dbMain=id end G.ubtn(o,id,label,PX+24,394-bn*78,PW-48,66,yellow,function() G.navFocus.play=id act() end) bn=bn+1 end
  local function sel(x,y,w,h,id) G.dbSelId=id or G.dbSelId G.ubox(o,x,y,w,h,G.navShown and C.wh or C.ye,3) end   -- [dbnav] with a controller only the focus is yellow
  local function prices(cash,res,vals)
   if cash and cash>0 then prow('CASH',G.dbMoney(K[1])..' / '..G.dbMoney(cash),K[1]>=cash and C.gn or C.rd) end
   for i=1,4 do if res and res[i]>0 then prow(G.DBRES[i],K[i+1]..' / '..res[i],K[i+1]>=res[i] and C.gn or C.rd) end end
   for _,v in ipairs(vals or {}) do local h=G.dbHave(v[1]) prow(G.DBV[v[1]][1],h..' / '..v[2],h>=v[2] and C.gn or C.rd) end end
  -- a tile: name on top, picture in the middle, a small text bottom right
  local function tile(id,x,y,w,h,name,pic,gun,corner,cc,nc,on,act)
   rect(o,x,y,w,h,C.card,1) ut(o,name,x+14,y+11,w-20,24,#tostring(name)>19 and 17 or 20,'l',nc or C.wh)
   if pic then if gun then local pw=math.min(w-20,(h-44)*2,240) G.uimg(o,pic,x+(w-pw)/2,y+38+(h-44-pw/2)/2,pw,pw/2) else local s=math.min(104,h-50) G.uimg(o,pic,x+(w-s)/2,y+40+(h-46-s)/2,s,s) end end
   if corner then ut(o,corner,x+14,y+h-34,w-26,26,20,'r',cc or C.wh) end
   if on then sel(x,y,w,h,id) end if act then hit2(o,id,x,y,w,h,act) end end
  if tab=='stash' then
   local st=type(G.cfg)=='table' and type(G.cfg.dmz_stash)=='table' and G.cfg.dmz_stash or {} local vn=G.dbVou()
   local guns,vest,bag,wl,il={},nil,{},{},{} local pk,pi=G.BAGSZ[0],nil for i,x in ipairs(items) do
    if x.l==1 then if G.dbPack(x) then pk,pi=G.dbPack(x),i elseif x.t=='B' then bag[#bag+1]=i elseif x.t=='G' then guns[#guns+1]=i elseif x.t=='V' then vest=i end
    elseif x.t=='G' then wl[#wl+1]=i else il[#il+1]=i end end
   -- guns by name; vests (more plates first), then items by name (Luka 2026-12-19: one page, guns first)
   local function by(a,b) local p,q=items[a],items[b] if p.t~=q.t then return p.t=='V' end
    if p.t=='V' and (tonumber(p.p) or 0)~=(tonumber(q.p) or 0) then return (tonumber(p.p) or 0)>(tonumber(q.p) or 0) end
    local m,n=string.upper(tostring(p.n or '')),string.upper(tostring(q.n or '')) if m~=n then return m<n end return a<b end
   table.sort(wl,by) table.sort(il,by)
   -- what is selected; after a change its index may be another one
   local s=G.dbSel.stash local si
   if type(s)=='table' then
    if items[s.i] and G.dbItemSig(items[s.i])==s.s then si=s.i else for i,x in ipairs(items) do if not si and G.dbItemSig(x)==s.s then si=i end end end
    if si then s.i=si end end
   if G.modRes then local i=G.modFind(G.modRes) if i then si=i else G.modRes=nil end end   -- [gunmod] a new build waits for its price
   si=si or guns[1] or wl[1] or vest or il[1] or bag[1] or pi
   local function locked(i) if tonumber(items[i].b)~=1 then return false end G.dbSay((tonumber(G.cfg.bo6_lost) or 0)>0 and 'THIS GUN WAITS FOR YOUR MISSING BO6 FILES' or 'THIS GUN NEEDS BO6 GUNS '..(tonumber(G.cfg.bo6_on)==1 and 'OFF' or 'ON'),true) G.dbRedraw() return true end   -- [bo6onoff] lab_offline.c dmz_set_locked
   local function act(i) if items[i].l~=1 and locked(i) then return end G.dbSel.stash={i=i,s=G.dbItemSig(items[i])} move(i) end   -- the moved item stays the one shown, also when it was only shown because nothing was picked yet
   local function click(i) return function() if si==i and type(s)~='nil' then act(i) else pick({i=i,s=G.dbItemSig(items[i])}) end end end
   local function itile(id,i,x,y,w,h) local it=items[i] local pic,gun=G.dbItemPic(it) local q=tonumber(it.q) or 1
    tile(id,x,y,w,h,string.upper(tostring(it.n or '')),pic,gun,q>1 and 'x'..q or it.t=='V' and string.rep('|',tonumber(it.p) or 1) or tonumber(it.s)==1 and 'INSURED' or nil,it.t=='V' and C.bl or it.t=='G' and C.ye or C.wh,nil,si==i,click(i)) end
   -- left: the loadout
   G.uhead(o,'LOADOUT',-904,-420,400,'LOST WHEN YOU DIE')
   local L={{'gun',guns[1],'GUN 1'},{'gun',guns[2],'GUN 2'},{'vest',vest,'NO VEST'}}
   local h=150 local y=-384
   for k,e in ipairs(L) do
    if e[2] then itile('WZMStashL'..e[2],e[2],-904,y,400,h)
    else rect(o,-904,y,400,h,C.card,0.6) ut(o,e[3],-890,y+11,380,24,20,'l',C.dim) end
    y=y+h+12 end
   G.uhead(o,'BACKPACK',-904,y+8,400,#bag..' / '..pk) y=y+44
   rect(o,-904,y,400,74,C.card,pi and 1 or 0.6) G.uimg(o,G.dbPackIcon(pk),-894,y+7,60,60) ut(o,G.dbPackName(pk),-820,y+12,300,26,21,'l',pi and C.wh or C.gr) ut(o,pk..' PLACES',-820,y+40,300,24,18,'l',C.gr)
   if pi then if si==pi then sel(-904,y,400,74,'WZMStashP'..pi) end hit2(o,'WZMStashP'..pi,-904,y,400,74,click(pi)) end y=y+82
   for k=1,pk do local x,yy,i=-904+((k-1)%5)*82,y+math.floor((k-1)/5)*82,bag[k] rect(o,x,yy,74,74,C.card,i and 1 or 0.6)
    if i then local it=items[i] G.uimg(o,(G.dbItemPic(it)),x+7,yy+7,60,60) if (tonumber(it.q) or 1)>1 then ut(o,'x'..it.q,x+4,yy+50,66,22,17,'r',C.wh) end
     if si==i then sel(x,yy,74,74,'WZMStashB'..i) end hit2(o,'WZMStashB'..i,x,yy,74,74,click(i)) end end
   -- middle: weapons, then items
   local rows={} local function grid(t,n,m,list,empty,more)
    rows[#rows+1]={h=36,draw=function(yy) G.uhead(o,t,-460,yy,960,(more or '')..n..' / '..m,n>m and C.rd) end}
    for r=1,math.max(1,math.ceil(#list/4)) do rows[#rows+1]={h=162,draw=function(yy)
     if #list==0 then rect(o,-460,yy,960,150,C.card,0.6) ut(o,empty,-460,yy+60,960,28,21,'c',C.dim) end
     for c=1,4 do local i=list[(r-1)*4+c]
      if i then itile('WZMStashS'..i,i,-460+(c-1)*243,yy,231,150) end end end} end end
   grid('WEAPONS',ng,mg,wl,'EXTRACT WITH A GUN TO KEEP IT','INSURANCE VOUCHERS: '..vn..'     ') rows[#rows].h=180 grid('ITEMS',nb,mb,il,'WHAT YOU CARRY OUT LANDS HERE')
   G.uscroll(o,'stash',rows,-460,960,-420,484,G.dbRedraw)
   -- right
   local M=G.modRes
   if M then
    panel(M.name,'NEW BUILD',M.pic,true) prow('ATTACHMENTS',M.atts..' / 5') prow('NEW ATTACHMENTS',M.new) prow('PRICE',G.dbMoney(M.cost),K[1]>=M.cost and C.gn or C.rd) prow('IN YOUR BANK',G.dbMoney(K[1]))
    pbtn('WZMDbAct',K[1]>=M.cost and 'PAY  '..G.dbMoney(M.cost) or 'NOT ENOUGH CASH',K[1]>=M.cost,function() G.modPay() end)
    pbtn('WZMDbKeep','KEEP THE OLD BUILD',false,function() G.modRes=nil G.dbRedraw() end)
   elseif not si then panel('EMPTY','BRING SOMETHING HOME FROM A RAID')
   else local it=items[si] G.dbFocSig2=G.dbItemSig(it) local v=G.dbVal(it) local pic,gun=G.dbItemPic(it) local q=tonumber(it.q) or 1
    panel(string.upper(tostring(it.n or '')),it.t=='G' and 'WEAPON' or it.t=='V' and 'PLATE CARRIER' or v and 'VALUABLE' or 'ITEM',pic,gun)
    prow('WORTH',G.dbMoney(G.dbWorth(it))) if q>1 then prow('HOW MANY',q) end if it.t=='V' then prow('ARMOR PLATES',tonumber(it.p) or 1) end
    local pz=G.dbPack(it) if pz then prow('PLACES',pz) prow('YOU WEAR',G.dbPackName(pk)) end
    if v then prow('BREAKS DOWN INTO',20*(v[2]+1)..' '..G.DBRES[v[5]]) end
    if it.t=='G' then local has=type(it.w)=='string' and it.w~='' if has then local n=G.modCount(it.w) prow('ATTACHMENTS',n..' / 5') if n<5 then prow('NEXT ATTACHMENT',G.dbMoney(G.modPrice(n,1))) end end
     if tonumber(it.s)==1 then prow('INSURED','COMES BACK ONCE',C.ye) else prow('YOUR VOUCHERS',vn,vn>0 and C.gn or C.rd) prow('2 FREE ONES IN',G.dbVouIn()) end end
    pbtn('WZMDbAct',it.l==1 and (pz and 'TAKE OFF' or 'TO STASH') or pz and 'WEAR' or 'TO LOADOUT',true,function() act(si) end)
    if it.t=='G' then pbtn('WZMDbMod','MODIFY',false,function() if not locked(si) then G.modStart(si) end end)
     if tonumber(it.s)~=1 then pbtn('WZMDbIns','INSURE  (1 VOUCHER)',false,function() G.dbInsure(si,it) end) end end
    if it.l~=1 then
     if v then pbtn('WZMDbBreak','BREAK DOWN',false,function() G.dbBreak(si,it) end) end
     pbtn('WZMDbSell','SELL  '..G.dbMoney(G.dbWorth(it)),false,function() G.dbSell(si,it) end) end
   end
  elseif tab=='craft' then
   local c=G.dbCat or 1 G.uhead(o,'CATEGORY',-904,-420,400)
   for i,t in ipairs(G.DBCAT) do local y=-384+(i-1)*84 rect(o,-904,y,400,72,c==i and C.btn or C.card,1) if c==i then rect(o,-904,y,5,72,C.ye,1) end
    ut(o,t,-880,y+22,360,30,24,'l',C.wh) hit2(o,'WZMDbCat'..i,-904,y,400,72,function() G.dbCat=i G.dbSel.craft=nil G.dbRedraw() end) end
   if c==7 then   -- [bpvendor]
    local L={} for _,id in ipairs(type(G.cfg.dmz_stash)=='table' and G.cfg.dmz_stash.bps or {}) do local b=G.dbBpInfo(tonumber(id)) if b then L[#L+1]=b end end table.sort(L,function(a,b) if a.name~=b.name then return a.name<b.name end return a.id<b.id end)
    local si=G.dbSel.bp local b for _,x in ipairs(L) do if x.id==si then b=x end end b=b or L[1]
    local rows={{h=36,draw=function(yy) G.uhead(o,'BLUEPRINTS',-460,yy,960,'THE VENDOR SELLS NEW ONES EVERY DAY') end}}
    if #L==0 then rows[2]={h=60,draw=function(yy) ut(o,'NO BLUEPRINT BOUGHT YET',-460,yy+14,960,30,23,'l',C.gr) end} end
    for r=1,math.ceil(#L/3) do rows[#rows+1]={h=182,draw=function(yy) for q=1,3 do local x=L[(r-1)*3+q] if x then local ok=not G.dbShort(nil,x.res,x.vals)
     tile('WZMDbBp'..x.id,-460+(q-1)*324,yy,312,170,x.name,x.img,true,x.gun,C.gr,ok and C.wh or C.gr,b and b.id==x.id,function() G.dbSel.bp=x.id G.dbRedraw() end) end end end} end
    G.uscroll(o,'bp',rows,-460,960,-420,484,G.dbRedraw)
    if b then panel(b.name,'WEAPON BLUEPRINT',b.img,true) prow('WEAPON',b.gun) prow('ATTACHMENTS',b.parts) prices(nil,b.res,b.vals) prow('WEAPON STASH',ng..' / '..mg,ng>=mg and C.rd)
     local ok=not G.dbShort(nil,b.res,b.vals) pbtn('WZMDbAct',not ok and 'MATERIALS MISSING' or ng>=mg and 'STASH IS FULL' or 'PRINT',ok and ng<mg,function() G.dbBpPrint(b) end) end
   else
   local L={} for ri,r in ipairs(G.DBREC) do if r[1]==c then L[#L+1]=ri end end
   local si=G.dbSel.craft local had=si~=nil si=si or L[1] G.uhead(o,G.DBCAT[c],-460,-420,960)
   for j,ri in ipairs(L) do local r=G.DBREC[ri] local ok=not G.dbShort(nil,r[5],r[6])
    tile('WZMDbRec'..ri,-460+((j-1)%4)*243,-384+math.floor((j-1)/4)*202,231,190,r[2],G.dbRecPic(r),false,nil,nil,ok and C.wh or C.gr,si==ri,function() if had and si==ri then G.dbCraft(r) else pick(ri) end end) end
   local r=G.DBREC[si] if r then panel(r[2],G.DBCAT[c],G.dbRecPic(r)) prices(nil,r[5],r[6]) if r[3]=='Y' then prow('YOU HAVE',(G.dbVou())) prow('2 FREE ONES IN',G.dbVouIn()) else prow('WORTH',G.dbMoney(r[7])) end
    local ok=not G.dbShort(nil,r[5],r[6]) pbtn('WZMDbAct',ok and 'PRINT' or 'MATERIALS MISSING',ok,function() G.dbCraft(r) end) end
   end
  elseif tab=='gun' then
   local all=G.dbGuns() local c=G.dbGCat or 1 local have,tot,kn={},{},0
   for _,g in ipairs(all) do local k=G.dbKnown(g.i) tot[g.cls]=(tot[g.cls] or 0)+1 if k then have[g.cls]=(have[g.cls] or 0)+1 kn=kn+1 end end
   G.uhead(o,'WEAPON MANUALS',-904,-420,400,kn..' / '..#all)
   for i,t in ipairs(G.DBGCLS) do local y=-384+(i-1)*84 rect(o,-904,y,400,72,c==i and C.btn or C.card,1) if c==i then rect(o,-904,y,5,72,C.ye,1) end
    ut(o,t[2],-880,y+22,280,30,24,'l',C.wh) ut(o,(have[t[1]] or 0)..' / '..(tot[t[1]] or 0),-620,y+24,92,28,21,'r',C.gr)
    hit2(o,'WZMDbCat'..i,-904,y,400,72,function() G.dbGCat=i G.dbSel.gun=nil G.dbRedraw() end) end
   local L={} for _,g in ipairs(all) do if g.cls==G.DBGCLS[c][1] then L[#L+1]=g end end
   table.sort(L,function(a,b) local p,q=G.dbKnown(a.i),G.dbKnown(b.i) if p~=q then return p end return a.name<b.name end)
   local si=G.dbSel.gun local g for _,x in ipairs(L) do if x.i==si then g=x end end g=g or L[1]
   local rows={{h=36,draw=function(yy) G.uhead(o,G.DBGCLS[c][2],-460,yy,960,'EVERY MANUAL YOU BRING HOME UNLOCKS A GUN') end}}
   for r=1,math.ceil(#L/4) do rows[#rows+1]={h=162,draw=function(yy) for q=1,4 do local x=L[(r-1)*4+q] if x then local k=G.dbKnown(x.i)
    tile('WZMDbGun'..x.i,-460+(q-1)*243,yy,231,150,x.name,x.img,true,k and G.dbMoney(x.price) or 'LOCKED',k and (K[1]>=x.price and C.gn or C.rd) or C.dim,k and C.wh or C.dim,g and g.i==x.i,function() pick(x.i) end) end end end} end
   G.uscroll(o,'gun'..c,rows,-460,960,-420,484,G.dbRedraw)
   if g then local k=G.dbKnown(g.i) local ok=k and K[1]>=g.price and ng<mg panel(g.name,G.DBGCLS[c][2],g.img,true)
    prow('PRICE',G.dbMoney(g.price),K[1]>=g.price and C.gn or C.rd) prow('IN YOUR BANK',G.dbMoney(K[1])) prow('MANUAL',k and 'KNOWN' or 'NOT FOUND YET',k and C.gn or C.rd) prow('WEAPON STASH',ng..' / '..mg,ng>=mg and C.rd)
    pbtn('WZMDbAct',not k and 'LOCKED' or K[1]<g.price and 'NOT ENOUGH CASH' or ng>=mg and 'STASH IS FULL' or 'BUY',ok and true or false,function() G.dbGunBuy(g) end) end
  elseif tab=='vendor' then
   local L=G.dbVendor() local si=G.dbSel.vendor or 1
   local function vpic(v) return v.kind=='V' and (v.ref==3 and 'hud_icon_loot_armor_heavy' or 'hud_icon_loot_armor_medium') or G.dbIcon(v.ref) end
   G.uhead(o,'VALUABLES',-904,-420,1404,'NEW GOODS EVERY DAY') G.uhead(o,'GEAR',-904,-118,1404)
   for j,v in ipairs(L) do local ok=K[1]>=v.price
    tile('WZMDbBuy'..j,-904+((j-1)%6)*236,j<=6 and -384 or -82,224,236,v.name,vpic(v),false,G.dbMoney(v.price),ok and C.gn or C.rd,nil,si==j,function() pick(j) end) end
   local BL=G.dbBpOffer() G.uhead(o,'WEAPON BLUEPRINTS',-904,184,1404,'A BOUGHT ONE CAN BE PRINTED')   -- [bpvendor]
   for j,b in ipairs(BL) do local k=G.dbBpKnown(b.id)
    tile('WZMDbBuyBp'..j,-904+(j-1)*472,220,460,236,b.name,b.img,true,k and 'BOUGHT' or G.dbMoney(b.price),k and C.gr or K[1]>=b.price and C.gn or C.rd,nil,si==100+j,function() pick(100+j) end) end
   local b=BL[si-100] if b then local k=G.dbBpKnown(b.id) panel(b.name,'WEAPON BLUEPRINT',b.img,true) prow('WEAPON',b.gun) prow('ATTACHMENTS',b.parts) prow('PRICE',G.dbMoney(b.price),K[1]>=b.price and C.gn or C.rd) prow('IN YOUR BANK',G.dbMoney(K[1]))
    py=py+26 ut(o,'TO PRINT IT',PX+24,py,300,26,21,'l',C.wh) py=py+30 prices(nil,b.res,b.vals)
    if k then pbtn('WZMDbAct','TO THE 3D PRINTER',true,function() G.dbCat=7 G.dbSel.bp=b.id G.dbGo('craft') end) else pbtn('WZMDbAct',K[1]>=b.price and 'BUY' or 'NOT ENOUGH CASH',K[1]>=b.price,function() G.dbBpBuy(b) end) end end
   local v=L[si] if v then local val=type(v.ref)=='string' and v.ref:match('^valuable_(.+)$') panel(v.name,val and 'VALUABLE' or 'GEAR',vpic(v))
    prow('PRICE',G.dbMoney(v.price),K[1]>=v.price and C.gn or C.rd) prow('IN YOUR BANK',G.dbMoney(K[1])) if val then prow('YOU HAVE',G.dbHave(val)) end
    pbtn('WZMDbAct',K[1]>=v.price and 'BUY' or 'NOT ENOUGH CASH',K[1]>=v.price,function() G.dbBuy(v) end) end
  elseif tab=='ord' then
   local Q=G.dbQ() local groups={{},{},{}} local WHAT={'START RAIDS','EXTRACT','BRING HOME CASH','BRING HOME VALUABLES'}
   local function ready(q) return q.g and Q[q.g]>=q.n or q.d and not G.dbShort(nil,nil,q.d) end
   for j,q in ipairs(G.DBORD) do local g=G.dbOrdDone(j) and 3 or ready(q) and 1 or 2 groups[g][#groups[g]+1]=j end
   local si=G.dbSel.ord local had=si~=nil si=si or groups[1][1] or groups[2][1] or groups[3][1]
   local function part(q) if q.g then local m=q.g==3 and G.dbMoney or tostring local v=math.min(Q[q.g],q.n) return WHAT[q.g]..'  '..m(v)..' / '..m(q.n),v/q.n end
    local t,a,b={},0,0 for _,d in ipairs(q.d) do local h=math.min(G.dbHave(d[1]),d[2]) a=a+h b=b+d[2] t[#t+1]=G.DBV[d[1]][1]..' '..h..' / '..d[2] end return table.concat(t,',  '),a/b end
   local rows={} for g,t in ipairs({'READY TO COLLECT','ACTIVE','DONE'}) do if #groups[g]>0 then
    rows[#rows+1]={h=36,draw=function(y) G.uhead(o,t,-904,y,1404) end}
    for k,j in ipairs(groups[g]) do local q=G.DBORD[j] rows[#rows+1]={h=k==#groups[g] and 106 or 84,draw=function(y) local tx,f=part(q)
     rect(o,-904,y,1404,76,C.card,g==3 and 0.6 or 1) ut(o,q[1],-880,y+24,310,30,24,'l',g==3 and C.dim or C.wh) ut(o,g==3 and 'DONE' or tx,-580,y+26,740,28,21,'l',C.gr)
     if g~=3 then rect(o,196,y+35,260,6,C.line,1) if f>0 then rect(o,196,y+35,260*f,6,g==1 and C.gn or C.wh,1) end end
     if si==j then sel(-904,y,1404,76,'WZMDbOrd'..j) end hit2(o,'WZMDbOrd'..j,-904,y,1404,76,function() if had and si==j and g==1 then G.dbOrder(j) else pick(j) end end) end} end end end
   G.uscroll(o,'ord',rows,-904,1404,-420,484,G.dbRedraw)
   local q=G.DBORD[si] if q then local fin=G.dbOrdDone(si) local ok=not fin and ready(q) panel(q[1],fin and 'DONE' or q.d and 'DELIVERY' or 'GOAL')
    if not fin then if q.d then prices(nil,nil,q.d) else local m=q.g==3 and G.dbMoney or tostring prow(WHAT[q.g],m(math.min(Q[q.g],q.n))..' / '..m(q.n),ok and C.gn) end end
    py=py+26 ut(o,'REWARD',PX+24,py,200,26,21,'l',C.wh) py=py+30 prow('CASH',G.dbMoney(q.c)) for _,r in ipairs(q.r) do prow('ITEM',r[3]) end
    if not fin then pbtn('WZMDbAct',ok and (q.d and 'DELIVER' or 'COLLECT') or 'NOT DONE YET',ok,function() G.dbOrder(si) end) end end
  elseif tab=='ops' then G.dbOps(o,{panel=panel,prow=prow,pbtn=pbtn,sel=sel,hit=hit2})   -- [dmzop]
  else
   local si=G.dbSel.up or 1 G.uhead(o,'UPGRADES',-904,-420,1404)
   for i,u in ipairs(G.DBUP) do local y=-384+(i-1)*172 local lv=K[5+i] local c=u.c[lv+1] local function sh(v) return i==1 and G.dbMoney(v) or tostring(v) end
    rect(o,-904,y,1404,160,C.card,1) ut(o,u.t,-876,y+34,460,44,36,'l',C.wh) ut(o,u.d,-876,y+88,460,26,21,'l',C.gr)
    ut(o,c and (sh(u.v[lv+1])..'  >  '..sh(u.v[lv+2])) or sh(u.v[lv+1]),-380,y+62,520,38,30,'l',C.wh)
    for q=1,3 do rect(o,204+(q-1)*88,y+76,78,8,q<=lv and C.ye or C.line,1) end
    if si==i then sel(-904,y,1404,160,'WZMDbUp'..i) end hit2(o,'WZMDbUp'..i,-904,y,1404,160,function() pick(i) end) end
   local u=G.DBUP[si] local lv=K[5+si] local c=u.c[lv+1] panel(u.t,c and 'LEVEL '..(lv+1)..' OF 4' or 'FULLY UPGRADED')
   if c then local vals={} for q=2,#c do vals[#vals+1]=c[q] end prices(c[1],nil,vals) local ok=not G.dbShort(c[1],nil,vals) pbtn('WZMDbAct',ok and 'UPGRADE' or 'NOT ENOUGH YET',ok,function() G.dbUpgrade(si) end) end
  end
  if G.dbNewsP then G.dbSay(G.dbNewsP) G.dbNoteT=os.time()+6 G.dbNewsP=nil end   -- they stay until the stash is opened
  if G.dbNote and os.time()-(G.dbNoteT or 0)<6 then ut(o,G.dbNote,-460,494,960,30,23,'c',G.dbNoteBad and C.rd or C.gn) end
  if tab=='ops' and not G.dbSelId then G.dbSelId='WZMOps'..tostring(G.dbOpsS or 1) end G.dbNavFix(o)
  G.uLegend(o,'A  SELECT      LB / RB  TABS      B  BACK')
 end
 -- [dbnav] (2026-12-23) the DMZ pages with a controller. Before, "right" only knew what is at the same height: to the buttons at the
 -- bottom right (BUY, COLLECT, UPGRADE) one had to go all the way down first. Now: three columns (left list / middle / buttons).
 -- Up / down stay in a column (the list scrolls, then the top bar), left / right change it. A on an item selects it and goes to its
 -- main button, A there does it; left goes back to the item.
 function G.dbZone(it) local id=tostring(it.id) if it.y<-450 then return 'T' end if it.x>=544 then return 'R' end
  if id:find('^WZMDbCat') or id:find('^WZMStash[LPB]') or id:find('^WZMOps%d') then return 'L' end return 'M' end
 function G.dbItems(root,z) local l={} for _,it in ipairs(G.navItems[root] or {}) do if z:find(G.dbZone(it),1,true) then l[#l+1]=it end end return l end
 function G.dbItem(root,id) if id then for _,it in ipairs(G.navItems[root] or {}) do if it.id==id then return it end end end end
 function G.dbMainId(root)   -- never DISMISS by itself; a question starts on its safe answer
  if G.dopDis and G.dbItem(root,'WZMDbKeep') then return 'WZMDbKeep' end
  for _,id in ipairs({G.dbMain or '','WZMDbAct','WZMDbSw1','WZMDbNext'}) do if G.dbItem(root,id) then return id end end end
 function G.dbNavFix(root)   -- after a (re)draw: the focus is on something that exists
  local f=G.navFocus.play local it=G.dbItem(root,f) local btn=type(f)=='string' and (f:find('^WZMDbAct') or f:find('^WZMDbKeep') or f:find('^WZMDbSw') or f:find('^WZMDbNext') or f:find('^WZMDbDis') or f:find('^WZMDbEdit') or f:find('^WZMDbLook') or f:find('^WZMDbMod') or f:find('^WZMDbIns') or f:find('^WZMDbBreak') or f:find('^WZMDbSell'))
  local other=btn and G.dbFocSig~=G.dbFocSig2 G.dbFocSig=G.dbFocSig2   -- sold: the panel now shows another item, a second A must not sell that too
  if it and not (other and f~='WZMDbAct') then return end
  local m=(btn or G.modRes and G.dbTab=='stash') and G.dbMainId(root) or nil if m then G.navFocus.play=m return end
  if G.dbItem(root,G.dbSelId) then G.navFocus.play=G.dbSelId return end
  local l=G.dbItems(root,'M') if #l==0 then l=G.dbItems(root,'L') end if #l==0 then l=G.dbItems(root,'R') end G.navFocus.play=l[1] and l[1].id or nil end
 function G.dbNav(k)
  if not G.navShown then G.navShown=true G.dbRedraw() end   -- the mark of the selected item turns white, the focus is the yellow one
  local root=G.playOverlay local cur=G.dbItem(root,G.navFocus.play) if not cur then G.dbNavFix(root) cur=G.dbItem(root,G.navFocus.play) end if not cur then return end
  local z=G.dbZone(cur) local function to(it) if it then G.navFocus.play=it.id return true end end
  if k=='A' then
   if (z=='M' or z=='L') and not cur.id:find('^WZMDbCat') then
    if cur.id~=G.dbSelId then pcall(cur.action) end root=G.playOverlay if root and G.playKind=='stash' then local m=G.dbMainId(root) if m then G.navFocus.play=m end end
   else pcall(cur.action) end return end
  local function near(zs,dx,dy) local l=G.dbItems(root,zs) return G.navMove(cur,l,dx,dy) or G.navMove(cur,l,dx,dy,true) end
  if k=='U' or k=='D' then local d=k=='D' and 1 or -1
   if z=='T' then if d==1 then to(near('LM',0,1) or near('R',0,1)) end return end
   for _=1,4 do
    local n=G.navMove(cur,G.dbItems(root,z),0,d) if n and math.abs((n.y+n.h/2)-(cur.y+cur.h/2))>8 then to(n) return end
    local s=G.uScr if z=='R' or not s or cur.x<s.x or cur.x>=s.x+s.w or not s.go(d) then break end   -- the end of what is shown: scroll
    root=G.playOverlay cur=G.dbItem(root,cur.id) if not cur then return end end
   if d==-1 then to(near('T',0,-1)) end return end
  local d=k=='>' and 1 or -1
  if to(G.navMove(cur,G.dbItems(root,z),d,0)) or z=='T' then return end
  if d==1 then if z=='L' and to(near('M',1,0)) then return end if z~='R' then local m=G.dbMainId(root) to(m and G.dbItem(root,m) or near('R',1,0)) end
  elseif z=='R' then to(G.dbItem(root,G.dbSelId) or near('M',-1,0) or near('L',-1,0)) elseif z=='M' then to(near('L',-1,0)) end end
 -- ===== [gunstats] a gun's seven values as the game's own attachment page works them out (0..100), drawn as bars on our Gunsmith and
 -- its attachment picker (green / red: what the marked attachment adds or takes; Luka 2026-12-19: "the weapon stats are missing that you drafted")
 G.GSTAT={{'DAMAGE','DAMAGE'},{'RANGE','RANGE'},{'ACCURACY','ACCURACY'},{'RECOIL','RECOIL'},{'MOBILITY','MOBILITY'},{'HANDLING','HANDLING'},{'FIRE_RATE','FIRE RATE'}}
 G.gstC={}
 function G.gstKey(wt) local l={} for _,a in pairs(type(wt.attachments)=='table' and wt.attachments or {}) do if type(a)=='table' and a.ref and a.ref~='none' then l[#l+1]=a.ref end end table.sort(l) return tostring(wt.weapon)..'+'..table.concat(l,'+') end
 function G.gunStats(wt)   -- a weapon table -> {DAMAGE=45,...,rounds=30} or nil
  if type(wt)~='table' then return end local k=G.gstKey(wt) local c=G.gstC[k] if c~=nil then return c or nil end
  local ok,r=pcall(function()
   local none={ref='none',category='muzzle',variants={},gunsmithAttach={challengeID={},lootID=-1},unlocked=true,image='',name=''}
   local t=ATTACHMENT.GetBaseCompareAttachmentAttributesDetails(0,wt,none,wt,{modifiersValues={}}) local o={}
   for _,s in ipairs(G.GSTAT) do o[s[1]]=tonumber(t[s[1]].total) or 0 end
   pcall(function() o.rounds=tonumber(GUNSMITH.GetWeaponDetails(0,wt).roundCount) end) return o end)
  if not ok then G.log[#G.log+1]='log:gun stats error '..tostring(r) end
  G.gstC[k]=ok and r or false return ok and r or nil end
 function G.gstWith(wt,old,new,cat)   -- the same gun with one attachment changed
  local t={} for k,v in pairs(wt) do t[k]=v end t.attachments={} local done=false
  for i,a in ipairs(wt.attachments or {}) do local b={} for k,v in pairs(a) do b[k]=v end if not done and old and old~='none' and b.ref==old then b.ref=new b.variantID=0 done=true end t.attachments[i]=b end
  if not done and new~='none' then for _,b in ipairs(t.attachments) do if b.ref=='none' then b.ref=new b.category=cat b.variantID=0 done=true break end end end
  return t end
 function G.ustats(p,y,a,b,x0,cols)   -- the bars, four to a row; b = the values with the marked attachment
  x0=x0 or -904 cols=cols or 4 local C,ut=G.UC,G.ut local h=LUI.UIElement.new() h:SetAnchorsAndPosition(0,0,0,0,0,0,0,0) p:addElement(h)
  for i,s in ipairs(G.GSTAT) do local x,yy=x0+((i-1)%cols)*366,y+math.floor((i-1)/cols)*36
   local v=math.max(0,math.min(100,a[s[1]] or 0)) local w=math.max(0,math.min(100,b and b[s[1]] or v)) local lo,hi=math.min(v,w),math.max(v,w)
   ut(h,s[2],x,yy,130,26,20,'l',C.gr) G.urect(h,x+128,yy+9,200,8,C.line,1) G.urect(h,x+128,yy+9,2*lo,8,C.wh,1) if hi>lo then G.urect(h,x+128+2*lo,yy+9,2*(hi-lo),8,w>v and C.gn or C.rd,1) end end
  local r,r2=a.rounds,b and b.rounds if r then local x,yy=x0+(7%cols)*366,y+math.floor(7/cols)*36 ut(h,'ROUNDS',x,yy,130,26,20,'l',C.gr) ut(h,tostring(r2 or r),x+128,yy-1,200,28,22,'l',r2 and r2~=r and (r2>r and C.gn or C.rd) or C.wh) end
  return h end
 function G.gstShow(p,y,a,b)   -- redrawn only when the values change
  local k='' for _,t in ipairs({a or {},b or {}}) do for _,s in ipairs(G.GSTAT) do k=k..tostring(t[s[1]])..',' end k=k..tostring(t.rounds)..';' end
  if G.gstFor==p and G.gstSig==k then return end if G.gstEl and G.gstFor==p then pcall(function() G.gstEl:RemoveFromParent() end) end
  G.gstFor=p G.gstSig=k G.gstEl=a and G.ustats(p,y,a,b) or nil end
 -- ===== [buildcode] every gun build has a code of 16 characters to share (Luka 2026-12-19: "add a generated code for each weapon
 -- build so you can share them so people can put them into the game and get the same build"): shown on the Gunsmith with COPY,
 -- typed in or pasted on LOADOUTS and in weapon select. 80 bits: version 3, gun 8, blueprint 8 (0 = none), 5 attachments of 9
 -- (0 = none), check 16. The numbers are places in lists sorted by the game's own names (the same game data on every platform);
 -- the check covers the names themselves, so a wrong letter or other game data is refused. The camo is not part of it.
 G.BCS='23456789ABCDEFGHJKLMNPQRSTUVWXYZ'
 function G.bcGuns() if not G.bcGunL then local l={} for _,w in ipairs(G.wListAll and G.wListAll() or {}) do l[#l+1]=w.ref end if #l==0 then return l end table.sort(l) G.bcGunL=l end return G.bcGunL end
 function G.bcBps(ref)   -- the loot numbers of every blueprint of a gun
  if type(WEAPON.allLootMods)~='table' or next(WEAPON.allLootMods)==nil then pcall(WEAPON.PopulateLootMods) end
  local l={} for _,m in ipairs(type(WEAPON.allLootMods)=='table' and WEAPON.allLootMods[ref] or {}) do pcall(function() local id=tonumber(m.weaponData.lootID) if id and (tonumber(m.variantData.variantID) or 0)~=0 then l[#l+1]=id end end) end
  table.sort(l) return l end
 function G.bcSum(ref,bp,atts) local h=7 for c in (ref..'|'..bp..'|'..table.concat(atts,'|')):gmatch('.') do h=(h*31+c:byte())%65521 end return h end
 function G.bcFind(l,v) for i,x in ipairs(l) do if x==v then return i end end end
 function G.bcPack(f)   -- {value,bits}... -> text, 5 bits a character
  local b={} for _,e in ipairs(f) do local v=e[1] for i=e[2]-1,0,-1 do b[#b+1]=math.floor(v/2^i)%2 end end
  local t='' for i=1,#b,5 do local v=0 for j=0,4 do v=v*2+(b[i+j] or 0) end t=t..G.BCS:sub(v+1,v+1) if #t%5==4 and i+5<=#b then t=t..'-' end end return t end
 function G.bcRec(n) return ('_'..n..'_'):find('_rec_',1,true)~=nil end   -- a gun's receiver: some blueprints list it, nobody can choose it
 function G.bcEncode(ws)   -- a loadout's gun -> code, or nil and the reason
  local ok,c,why=pcall(function()
   local ref=ws.weapon:get() local g=G.bcFind(G.bcGuns(),ref) if not g then return nil,'no gun' end
   local id=tonumber(ws.lootItemID:get()) or 0 local bp=G.bcFind(G.bcBps(ref),id) or 0 if bp==0 then id=0 end
   local L=G.bcList(ref,id) local a={} for i=0,6 do local n pcall(function() n=ws.attachmentSetup[i].attachment:get() end) if type(n)=='string' and n~='' and n~='none' and not G.bcRec(n) then a[#a+1]=n end end
   table.sort(a) if #a>5 then return nil,'more than 5' end
   local f={{1,3},{g,8},{bp,8}} for i=1,5 do local k=0 if a[i] then k=G.bcFind(L,a[i]) if not k then return nil,'not in the list: '..a[i] end end f[#f+1]={k,9} end
   f[#f+1]={G.bcSum(ref,id,a),16} return G.bcPack(f) end)
  if ok then return c,why end return nil,tostring(c) end
 function G.bcDecode(t)   -- code -> {ref,id,atts}, or nil and what to show
  t=tostring(t):upper():gsub('[^%w]',''):gsub('O','0') if #t~=16 then return nil,'A BUILD CODE HAS 16 CHARACTERS' end
  local b={} for ch in t:gmatch('.') do local p=G.BCS:find(ch,1,true) if not p then return nil,'THIS IS NOT A BUILD CODE' end p=p-1 for i=4,0,-1 do b[#b+1]=math.floor(p/2^i)%2 end end
  local at=1 local function rd(n) local v=0 for _=1,n do v=v*2+b[at] at=at+1 end return v end
  if rd(3)~=1 then return nil,'THIS CODE IS WRONG OR FROM ANOTHER VERSION' end
  local ref=G.bcGuns()[rd(8)] local bp=rd(8) local k={} for i=1,5 do k[i]=rd(9) end local sum=rd(16)
  if not ref then return nil,'THIS CODE IS WRONG' end
  local id=bp>0 and G.bcBps(ref)[bp] or 0 if not id then return nil,'THIS CODE IS WRONG: CHECK THE CHARACTERS' end
  local np=0 for i=1,5 do if k[i]>0 then np=np+1 end end
  if np>0 and #G.bcAtts(ref)==0 then return nil,'WAIT',{ref=ref,id=id,np=np} end   -- the game has not loaded this gun's parts yet: checked in its Gunsmith
  local L=G.bcList(ref,id) local a={} for i=1,5 do if k[i]>0 then a[#a+1]=L[k[i]] or '?' end end
  if not id or G.bcSum(ref,id,a)~=sum then return nil,'THIS CODE IS WRONG: CHECK THE CHARACTERS' end
  return {ref=ref,id=id,atts=a} end
 function G.bcEquip(ws,b)   -- puts the build on a loadout's gun; a blueprint's own attachments keep their look
  local wt=b.id>0 and WEAPON.GenerateWeaponTableFromID(0,b.id) or WEAPON.GenerateWeaponTableFromRef(b.ref)
  if type(wt)~='table' then error('no weapon table') end
  local own={} for _,x in pairs(type(wt.attachments)=='table' and wt.attachments or {}) do if type(x)=='table' and x.ref then own[x.ref]=x end end
  wt.attachments={} for _,n in ipairs(b.atts) do wt.attachments[#wt.attachments+1]=own[n] or {ref=n,variantID=0,hasBPTune=0} end
  for n,x in pairs(own) do if G.bcRec(n) then wt.attachments[#wt.attachments+1]=x end end
  return WEAPON.EquipModification(ws,wt,0) end
 function G.bcUse(slot,text)   -- -> true, or false and what to show
  local b,why,pre=G.bcDecode(text) if why=='WAIT' then return G.bcLater(slot,text,pre) end if not b then return false,why end
  local ok,err=pcall(function() local ws=LOADOUT.GetLoadoutPlayerData(0,(G.loCur or 1)-1).weaponSetups[slot] G.bcEquip(ws,b) local c=G.bcEncode(ws) G.log[#G.log+1]='log:build code '..tostring(text)..' -> '..b.ref..' '..b.id..' '..table.concat(b.atts,',')..'; now '..tostring(c) end)
  if not ok then G.log[#G.log+1]='log:build code error '..tostring(err) return false,'THIS BUILD COULD NOT BE PUT ON' end
  return true end
 -- a code for a gun whose parts the game has not loaded yet: the plain gun goes on the loadout, its Gunsmith opens and the parts
 -- are put on there; a code that turns out wrong gives the old gun back
 function G.bcLater(slot,text,pre)
  local ok,err=pcall(function() local lo=(G.loCur or 1)-1 local ws=LOADOUT.GetLoadoutPlayerData(0,lo).weaponSetups[slot]
   local old=WEAPON.GenerateWeaponTable(ws) local wt=pre.id>0 and WEAPON.GenerateWeaponTableFromID(0,pre.id) or WEAPON.GenerateWeaponTableFromRef(pre.ref)
   if type(wt)~='table' or type(old)~='table' then error('no weapon table') end
   WEAPON.EquipModification(ws,wt,0) G.bcWait={slot=slot,lo=lo,text=text,ref=pre.ref,old=old,n=0,go=not G.insFlow} end)
  G.log[#G.log+1]='log:build code '..tostring(text)..': parts of '..tostring(pre.ref)..' are put on in the Gunsmith'..(ok and '' or (' error '..tostring(err)))
  if not ok then return false,'THIS BUILD COULD NOT BE PUT ON' end return true end
 function G.bcWaitTick()
  local w=G.bcWait if not w then return end w.n=w.n+1
  if w.n>600 then G.bcWait=nil return end
  if w.go and not w.pressed and w.n>5 and G.loRoot and not G.pkRoot and not G.loAct then   -- from LOADOUTS: press GUNSMITH (the insured gun's flow goes there by itself)
   G.loSel=w.slot+1 for _,it in ipairs(G.navItems[G.loRoot] or {}) do if it.id=='WZMLoGunsmith1' then w.pressed=true pcall(it.action) return end end end
  if not (G.gsRoot and G.gsKind=='main') or #G.bcAtts(w.ref)==0 then w.s=0 return end
  w.s=(w.s or 0)+1 if w.s<8 then return end G.bcWait=nil
  local b,why=G.bcDecode(w.text) local ok,err=pcall(function() local ws=LOADOUT.GetLoadoutPlayerData(0,w.lo).weaponSetups[w.slot]
   if b then G.bcEquip(ws,b) else WEAPON.EquipModification(ws,w.old,0) G.bcErr=G.nowMs() end end)
  G.log[#G.log+1]='log:build code '..w.text..' in the Gunsmith: '..(b and (b.ref..' '..b.id..' '..table.concat(b.atts,',')) or tostring(why))..(ok and '' or (' error '..tostring(err))) end
 function G.bcOf(ws)   -- the code of a loadout's gun, worked out again only when the build changes
  local s='' pcall(function() s=tostring(ws.weapon:get())..'|'..tostring(ws.lootItemID:get()) for i=0,6 do s=s..'|'..tostring(ws.attachmentSetup[i].attachment:get()) end end)
  if s=='' then return '' end
  local n=G.bcVal=='' and #G.bcAtts(s:match('^[^|]*')) or 0   -- no code yet: tried again when the game has loaded the gun's parts
  if G.bcSig~=s or n~=(G.bcLn or 0) then G.bcLn=#G.bcAtts(s:match('^[^|]*')) local c,why=G.bcEncode(ws) if c or G.bcSig~=s then G.log[#G.log+1]='log:build code '..s..' = '..tostring(c or why) end G.bcSig=s G.bcVal=c or '' if c then G.bcLn=0 end end return G.bcVal end
 function G.bcCopy(c) if not c or c=='' then return end G.pending[#G.pending+1]='clip:set='..c G.bcCopied=c G.bcCopyT=G.nowMs() end
 function G.bcJust(c) return c and c==G.bcCopied and G.nowMs()-(G.bcCopyT or 0)<2500 end
 -- the page to put a code in: 32 keys, PASTE, DELETE and USE; mouse, finger and controller
 G.BCACT={{'PASTE','Y'},{'DELETE','X'},{'CLEAR','LB'}}
 function G.bcOpen(slot,from,back)
  if not G.loFor or not G.loRoot or G.loAct then return end
  G.pk={kind='code',slot=slot,from=from,back=back,text='',idx=1} G.pkFor=G.loFor G.bcPage() end
 function G.bcType(c) local st=G.pk st.note=nil if c=='<' then st.text=st.text:sub(1,-2) elseif c=='' then st.text='' elseif #st.text<16 then st.text=st.text..c end G.bcPage() end
 function G.bcPaste() local st=G.pk st.wait=tostring(type(G.cfg)=='table' and G.cfg.clip or ''):match('^%d+') or '' st.waitT=G.nowMs() G.pending[#G.pending+1]='clip:get' end
 function G.bcTick()   -- the clipboard's text has come
  local st=G.pk if not (G.pkRoot and st and st.kind=='code' and st.wait) then return end
  local n,t=tostring(type(G.cfg)=='table' and G.cfg.clip or ''):match('^(%d+):(.*)$')
  if n and n~=st.wait then st.wait=nil t=t:upper():gsub('[^%w]','') if #t==16 then st.text=t st.note=nil else st.note='THERE IS NO BUILD CODE IN THE CLIPBOARD' end G.bcPage()
  elseif G.nowMs()-st.waitT>4000 then st.wait=nil st.note='THE CLIPBOARD COULD NOT BE READ' G.bcPage() end end
 function G.bcGo() local st=G.pk local ok,why=G.bcUse(st.slot,st.text) if not ok then st.note=why G.bcPage() return end
  if G.insFlow then G.insFlow.ok=true end local f=st.from G.pkClose() if f then G.navFocus.lo=f end end
 function G.bcBack() local st=G.pk local b,s,f=st.back,st.slot,st.from G.pkClose() if f then G.navFocus.lo=f end if b then G.pkOpen('weapon',s,f) end end
 function G.bcPage()
  local st=G.pk local old=G.pkRoot G.pkRoot=nil if old then pcall(function() old:RemoveFromParent() end) end
  local C,ut=G.UC,G.ut local o=LUI.UIButton.new();o.id='WZMPicker';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0) G.rootTap(o) G.navItems[o]={}
  G.urect(o,-1600,-900,3200,1800,C.bg,1)
  G.ubar(o,G.insFlow and 'STASH GUN' or 'LOADOUT '..(G.loCur or 1),function() G.uiBack() end,{{'BUILD CODE'}},1)
  G.uhead(o,'TYPE IN OR PASTE A BUILD CODE',-904,-420,1120,#st.text..' / 16')
  for i=1,16 do local x=-904+(i-1)*66+math.floor((i-1)/4)*21 G.urect(o,x,-384,60,84,C.card,1) G.ut(o,st.text:sub(i,i),x,-368,60,50,42,'c',C.wh) G.urect(o,x,-304,60,4,i==#st.text+1 and C.ye or C.line,1) end
  local i=0 for ch in G.BCS:gmatch('.') do i=i+1 local x,y=-904+((i-1)%8)*141,-256+math.floor((i-1)/8)*104 local k,n=ch,i
   G.urect(o,x,y,133,94,C.card,1) ut(o,ch,x,y+24,133,46,38,'c',C.wh) G.uhit(o,'WZMBcKey'..i,x,y,133,94,function() st.idx=n G.bcType(k) end) end
  for k,a in ipairs(G.BCACT) do G.ubtn(o,'WZMBcAct'..k,a[1],-904+(k-1)*376,176,368,72,false,function() G.bcAct(k) end) end
  -- right: what the code holds
  G.uhead(o,'BUILD',544,-420,360) G.urect(o,544,-384,360,868,C.card,1)
  local b,why,pre if #st.text==16 then b,why,pre=G.bcDecode(st.text) end if why=='WAIT' then b,why=pre,nil elseif b then why=nil end why=why or st.note
  if b then local nm,img=b.ref,nil for _,w in ipairs(G.wListAll()) do if w.ref==b.ref then nm,img=w.name,w.img end end
   if b.id>0 then pcall(function() local n=WEAPON.GetLootWeaponName(0,b.id) if type(n)=='string' and n~='' and not n:find('xhash',1,true) then nm=string.upper(n) end end) end
   ut(o,nm,568,-364,312,42,30,'l',C.wh) ut(o,b.id>0 and 'BLUEPRINT' or 'GUN',568,-318,312,26,20,'l',C.gr) G.uimg(o,img,564,-284,320,160)
   local y=-100 y=G.urow(o,'ATTACHMENTS',(b.np or #b.atts)..' / 5',568,y,312) if b.np then ut(o,'SHOWN IN THE GUNSMITH',568,y+12,312,26,18,'l',C.gr) end for _,n in ipairs(b.atts or {}) do ut(o,G.bcName(b.ref,n),568,y+12,312,26,20,'l',C.wh) y=y+38 end
  else ut(o,'EVERY GUN IN THE GUNSMITH',568,-356,312,26,20,'l',C.gr) ut(o,'HAS A CODE TO SHARE.',568,-328,312,26,20,'l',C.gr) end
  if why then ut(o,why,-904,272,1120,30,24,'l',C.rd) end
  G.ubtn(o,'WZMBcUse','USE THIS BUILD',568,394,312,66,b~=nil,function() G.bcGo() end)
  G.uLegend(o,'A  TYPE      X  DELETE      Y  PASTE      START  USE      B  BACK')
  G.navFocus.pk=st.idx<=32 and 'WZMBcKey'..st.idx or st.idx<=35 and 'WZMBcAct'..(st.idx-32) or 'WZMBcUse'
  G.pkRoot=o G.pkFor:addElement(o) if G.loRoot then pcall(G.loRoot.SetAlpha,G.loRoot,0) end end
 function G.bcAct(k) if k==1 then G.bcPaste() else G.bcType(k==2 and '<' or '') end end
 function G.bcEvent(k) local st=G.pk local i=st.idx G.navShown=true
  if k=='B' then return G.bcBack() elseif k=='X' then return G.bcType('<') elseif k=='Y' then return G.bcPaste() elseif k=='S' then return G.bcGo() elseif k=='L' then return G.bcType('') end
  if k=='A' then if i<=32 then return G.bcType(G.BCS:sub(i,i)) elseif i<=35 then return G.bcAct(i-32) else return G.bcGo() end end
  if i<=32 then local c,r=(i-1)%8,math.floor((i-1)/8)
   if k=='<' then i=c>0 and i-1 or i elseif k=='>' then i=c<7 and i+1 or 36 elseif k=='U' then i=r>0 and i-8 or i elseif k=='D' then i=r<3 and i+8 or 33+math.min(2,math.floor(c/8*3)) end
  elseif i<=35 then if k=='<' then i=math.max(33,i-1) elseif k=='>' then i=i+1 elseif k=='U' then i=25+(i-33)*3 end
  else if k=='<' or k=='U' then i=k=='U' and 32 or 35 end end
  if i~=st.idx then st.idx=i G.bcPage() end end
 function G.pvTick() local v=G.pkPv if not v then return end if not G.pkRoot then G.pkPv=nil return end v.n=v.n+1 if v.n==2 then v.f(v.ref) if not G.insFlow or G.insFlow.pv then G.pkPv=nil end elseif v.n>=9 then G.pkPv=nil if G.insFlow then G.insFlow.pv=true end G.pkPrevRef=nil v.f(v.ref) end end
 G.bcAttC={}
 function G.bcAtts(ref)   -- every attachment a gun can take, sorted
  local l=G.bcAttC[ref] if l then return l end l={}
  local seen={} for _,m in ipairs(LUI.FlowManager.GetFlowManager(LUI.primaryRoot).menuInfoStack or {}) do pcall(function()
   for _,t in pairs(m.scopedData.attachmentData[ref..'_mp'].attachments) do for _,a in ipairs(t) do local n=tostring(a.ref) if n~='none' and n~='' and not seen[n] then seen[n]=true l[#l+1]=n end end end end) end
  table.sort(l) if #l>0 then G.bcAttC[ref]=l end return l end
 function G.bcList(ref,id)   -- the gun's attachments, and behind them those only this blueprint has
  local l={} local has={} for _,n in ipairs(G.bcAtts(ref)) do l[#l+1]=n has[n]=true end if #l==0 or not id or id==0 then return l end
  local x={} pcall(function() for _,a in pairs(WEAPON.GenerateWeaponTableFromID(0,id).attachments or {}) do local n=type(a)=='table' and tostring(a.ref or '') or '' if n~='' and n~='none' and not has[n] and not G.bcRec(n) then x[#x+1]=n has[n]=true end end end)
  table.sort(x) for _,n in ipairs(x) do l[#l+1]=n end return l end
 function G.bcName(ref,n) return string.upper(tostring(G['gsName_'..n] or n)) end
 -- ===== [ready] DMZ: PLAY opens a pop-up with the loadout, READY starts the raid (Luka 2026-12-18: "When a player presses
 -- play, a pop up should appear showing them the loadout and then they press ready and be queued into the map. everyone who
 -- is inside the lobby should also be brought to that screen once the host is on it. but the host can only start the match
 -- once everybody is ready") ==================================================================================
 -- Alone: READY starts. Host: field 15 of the lobby payload = a round number while the pop-up is open (0 = closed); a guest
 -- opens the same pop-up and answers with lan:lobby_ready=<own id>:<round>:<squad * 2 + ready>, which travels in its search request
 -- (lab_offline.c / wzm_android.js [ready]); the host reads cfg.lobby_guests {'<age s>|<gamertag>|<note>'}.
 function G.readyId(m) if not m then return 'n'..G.lobbyNorm(G.pname):gsub('[^%w]','') end
  local id='' pcall(function() id=string.format('%.17g',m.xuid) end) return (id:gsub('[^%w]','')) end
 function G.readyList()   -- role, rows {name, me, host, ready}, how many are not ready
  local role,humans,host,me=G.lobbyRole() local L,miss={},0
  if role=='solo' then return role,{{name=(me and me.name) or G.pname or 'PLAYER',me=true,ready=G.rdyMe}},G.rdyMe and 0 or 1 end
  local notes={}
  for _,e in ipairs(type(G.cfg)=='table' and type(G.cfg.lobby_guests)=='table' and G.cfg.lobby_guests or {}) do
   local age,tag,id,round,r=tostring(e):match('^(%d+)|(.*)|([^:|]*):(%d+):(%d)$')
   if id and tonumber(age)<=8 and tonumber(round)==G.rdyRound then local q={rd=tonumber(r)%2==1,sq=math.floor(tonumber(r)/2)} notes[id]=q notes['n'..G.lobbyNorm(tag):gsub('[^%w]','')]=q end
  end
  local cnt={}   -- [dmzguest] places per squad: the host is in squad 0, the others where they want while there is room (3 each)
  local function seat(w) for k=0,4 do local q=(w+k)%5 if (cnt[q] or 0)<3 then cnt[q]=(cnt[q] or 0)+1 return q end end return 4 end
  if role=='host' then cnt[0]=1 table.sort(humans,function(x,y) return (tonumber(x.idx) or 0)<(tonumber(y.idx) or 0) end) end
  for _,m in ipairs(humans) do
   local mine=m==me or m.me local rd,sq
   if role=='host' then
    if mine then rd,sq=G.rdyMe and true or false,0
    else local q=notes[G.readyId(m)] or notes['n'..G.lobbyNorm(m.name):gsub('[^%w]','')] rd=q and q.rd or false sq=seat(q and q.sq or 0) end
   else local v=G.lobbyView local q=v and v.rdyIds and v.rdyIds[tostring(math.floor(tonumber(m.idx) or -1))]
    rd,sq=q and q.rd or false,q and q.sq or 0
    if mine then if rd~=(G.rdyMe and true or false) then G.rdyWait=G.rdyMe else G.rdyWait=nil end rd=G.rdyMe and true or false if not q or (G.tkN or 0)-(G.rdySqN or -99)<25 then sq=G.rdySq or 0 end end end
   if not rd then miss=miss+1 end
   L[#L+1]={name=m.name,me=mine,host=m==host,ready=rd,sq=sq,id=G.readyId(m),idx=math.floor(tonumber(m.idx) or 0)}
  end
  return role,L,miss
 end
 function G.readySend()   -- a guest's answer
  local _,_,_,me=G.lobbyRole()
  local n=(G.rdyOn and G.rdyRound and G.rdyGuest) and (G.readyId(me)..':'..G.rdyRound..':'..((G.rdySq or 0)*2+(G.rdyMe and 1 or 0))) or ''
  if n~=G.rdySent then G.rdySent=n G.pending[#G.pending+1]='lan:lobby_ready='..n if n~='' then G.pending[#G.pending+1]='lan:lobby_poll' end end
 end
 function G.readyShow()
  local f=G.playOverlay and G.playKind=='ready' and G.navFocus.play or 'WZMReadyGo'
  local top=topMenu() if not top or not top.menu then return end
  G.navFocus.play=f G.playOpen(top.menu,'ready') G.navFocus.play=f
 end
 function G.readyOpen(why)
  if G.android and (G.lnRoot or (G.scN or 0)-(G.scLnN or -99)<10) then return end
  local role=G.lobbyRole() G.rdyGuest=role=='guest'
  if G.rdyGuest then G.rdyRound=G.lobbyView and G.lobbyView.rdy or 0 if G.rdyRound==0 then return end
  else G.rdyRound=os.time()%9000+1 end
  G.rdyOn=true G.rdyMe=false G.rdyAt=G.tkN or 0
  G.log[#G.log+1]='log:ready: pop-up open ('..role..', round '..G.rdyRound..', '..tostring(why)..')'
  G.readySend() G.readyShow()
 end
 function G.readyClose(why)
  if G.rdyOn then G.log[#G.log+1]='log:ready: pop-up closed ('..tostring(why)..')' end
  if G.rdyGuest then G.rdyAway=G.rdyRound end   -- a guest that closes it: not ready; its START tile opens it again
  G.rdyOn=false G.rdyMe=false G.readySend()
  if G.playOverlay and G.playKind=='ready' then G.playClose() end
 end
 -- [dmzop] can the operator of the active slot go? nil = yes (or no slots here: Android), else the state, a line for the player
 -- and what the big button says. "In a raid" ends by itself about 5 s after a raid or a crash; never blocks longer than 20 s.
 function G.readyOp()
  local d=G.dops() local x=d and d.s[(tonumber(d.a) or 0)+1] if not x then return end
  local st=tonumber(x.st) if st~=2 then G.rdyOp2=nil end
  if st==1 then return end
  if st==2 then G.rdyOp2=G.rdyOp2 or os.time() if os.time()-G.rdyOp2>20 then return end return 2,'YOUR LAST RAID IS STILL BEING COUNTED','ONE MOMENT' end
  if st==3 then return 3,tostring(x.n)..' IS KILLED IN ACTION: BUY THEM BACK OR SEND ANOTHER OPERATOR','GO TO OPERATORS' end
  return 0,'NO OPERATOR IN THIS SLOT: RECRUIT ONE OR SEND ANOTHER','GO TO OPERATORS'
 end
 function G.readyPress()
  local n=G.tkN or 0 if n-(G.rdyAt or -9)<2 then return end G.rdyAt=n   -- one press seen twice; the press that opened the pop-up
  local role,_,miss=G.readyList()
  do local a,b=G.dbCount() local c,d=G.dbMax() if not G.rdyMe and (a>c or b>d) then   -- [dbase] as in MW4: first make room
   G.dbTab='stash' G.dbSay((a>c and 'THE WEAPON STASH' or 'THE ITEM STASH')..' IS TOO FULL: SELL SOMETHING',true)
   local top=topMenu() if top and top.menu then G.playOpen(top.menu,'stash') end return end end
  do local st,say=G.readyOp() if not G.rdyMe and st then   -- [dmzop] no raid without a ready operator
   G.log[#G.log+1]='log:ready: refused, '..say
   if st==2 then return end
   G.dbTab='ops' G.dbSel=G.dbSel or {} G.dbSel.ops=(tonumber(G.dops().a) or 0)+1 G.dbSay(say,true) G.dbNoteT=os.time()+6
   local top=topMenu() if top and top.menu then G.playOpen(top.menu,'stash') end return end end
  if role=='solo' or (role=='host' and G.rdyMe and miss==0) then
   G.log[#G.log+1]='log:ready: '..(role=='solo' and 'ready' or 'everybody is ready')..', the match starts'
   G.squadSend(true)
   G.rdyOn=false G.rdyMe=false G.playClose() if G.pcStartReal then G.pcStartReal() end return
  end
  G.rdyMe=not G.rdyMe G.log[#G.log+1]='log:ready: '..(G.rdyMe and 'ready' or 'not ready')..' ('..role..')'
  if role=='guest' then G.readySend() end
  G.readyShow()
 end
 -- [dmzguest] host: who is in which squad, for the runtime ("dmzs:<id>*<squad>;.."); it puts everybody there when the match starts
 function G.squadSend(force)
  local role,L=G.readyList() local t={}
  if role=='host' then for _,m in ipairs(L) do if not m.me then t[#t+1]=m.id..'*'..(m.sq or 0) end end elseif role=='guest' then return end
  t=table.concat(t,';') if force or t~=G.squadSent then G.squadSent=t G.pending[#G.pending+1]='dmzs:'..t end
 end
 -- a guest: the next squad with a free place (1 = the host's)
 function G.squadNext()
  local _,L=G.readyList() local cnt,own={},0 for _,m in ipairs(L) do if m.me then own=m.sq or 0 else cnt[m.sq or 0]=(cnt[m.sq or 0] or 0)+1 end end
  for k=1,5 do local q=(own+k)%5 if (cnt[q] or 0)<3 then G.rdySq=q G.rdySqN=G.tkN or 0 break end end
  G.rdyMe=false G.log[#G.log+1]='log:ready: squad '..(G.rdySq+1)..' wanted' G.readySend() G.readyShow()
 end
 function G.readySig() local role,L,miss=G.readyList() local t=role..miss..G.stashSig() for _,m in ipairs(L) do t=t..m.name..(m.ready and '+' or '-')..(m.sq or 0)..(m.host and '*' or '') end return t..tostring(G.rdyWait)..tostring((G.readyOp())) end
 function G.readyPage(o)   -- [ui2] in the look of the new pages
  local C,ut=G.UC,G.ut
  local role,L,miss=G.readyList() G.rdySig=G.readySig()
  local guns,vest,bag,pk={},nil,{},G.BAGSZ[0]
  for _,x in ipairs(G.stashItems()) do if x.l==1 then if G.dbPack(x) then pk=G.dbPack(x) elseif x.t=='B' then bag[#bag+1]=x elseif x.t=='G' then guns[#guns+1]=x elseif x.t=='V' then vest=x end end end
  local st=type(G.cfg)=='table' and type(G.cfg.dmz_stash)=='table' and G.cfg.dmz_stash or {}
  rect(o,-720,-430,1440,860,C.bg,0.99) rect(o,-720,-430,1440,84,C.top,1) rect(o,-720,-346,1440,4,C.ye,1)
  ut(o,'READY UP',-680,-409,500,44,38,'l',C.wh) ut(o,'DMZ   |   '..string.upper(tostring((G.playSummary()))),80,-401,600,30,24,'r',C.gr)
  -- left: the loadout
  G.uhead(o,'LOADOUT',-680,-316,640,'LOST WHEN YOU DIE')
  local np=vest and tonumber(vest.p) or 0
  local T={} for k=1,2 do local x=guns[k] T[k]=x and {string.upper(tostring(x.n)),(G.dbItemPic(x)),tonumber(x.s)==1 and 'INSURED' or '',C.ye,true} or {'NO GUN '..k,nil,'',C.gr,false} end
  T[#T+1]=vest and {np..'-PLATE VEST',(G.dbItemPic(vest)),string.rep('|',np),7123199,true,true} or {'NO VEST',nil,'',C.gr,false}
  for k,t in ipairs(T) do local x,y=-680+((k-1)%2)*326,-280+math.floor((k-1)/2)*166 local w=(#T==3 and k==3) and 640 or 314
   rect(o,x,y,w,154,C.card,t[5] and 1 or 0.6) ut(o,t[1],x+14,y+12,w-28,26,21,'l',t[5] and C.wh or C.dim)
   if t[2] then if t[6] then G.uimg(o,t[2],x+w/2-48,y+42,96,96) else G.uimg(o,t[2],x+w/2-100,y+30,200,100) end end
   ut(o,t[3],x+14,y+122,w-28,24,19,'r',t[4]) end
  G.uhead(o,G.dbPackName(pk),-680,66,640,#bag..' / '..pk)
  local bw=(640-(pk-1)*8)/pk local bi=math.min(84,bw-8)
  for k=1,pk do local x,it=-680+(k-1)*(bw+8),bag[k] rect(o,x,102,bw,104,C.card,it and 1 or 0.6)
   if it then G.uimg(o,(G.dbItemPic(it)),x+(bw-bi)/2,152-bi/2,bi,bi) if (tonumber(it.q) or 1)>1 then ut(o,'x'..it.q,x,178,bw-8,24,18,'r',C.wh) end end end
  G.ubtn(o,'WZMReadyStash','CHANGE LOADOUT',-680,226,640,62,false,function() G.rdyMe=false G.readySend() local top=topMenu() if top and top.menu then G.dbTab='stash' G.playOpen(top.menu,'stash') end end)
  -- right: the lobby
  G.uhead(o,#L>1 and 'LOBBY' or 'PLAYER',0,-316,680,(#L-miss)..' / '..#L..' READY',miss==0 and C.gn or C.gr)
  local step=#L>9 and 44 or 60
  for i,m in ipairs(L) do local y=-280+(i-1)*step if i>12 then break end
   rect(o,0,y,680,step-8,C.card,1) rect(o,0,y,5,step-8,m.ready and C.gn or C.line,1)
   ut(o,(tostring(m.name):gsub('%s','')=='' and 'YOU') or string.upper(tostring(m.name)),24,y+(step-36)/2,236,28,23,'l',C.wh)
   if #L>1 then ut(o,'SQUAD '..((m.sq or 0)+1)..(m.host and '  |  HOST' or ''),270,y+(step-34)/2,220,26,20,'l',m.host and C.ye or C.gr) end
   ut(o,m.ready and 'READY' or 'NOT READY',480,y+(step-36)/2,180,28,22,'r',m.ready and C.gn or C.gr)
  end
  -- bottom
  local big,sel='READY',true
  if role=='host' and G.rdyMe then if miss==0 then big='START MATCH' else big,sel='WAITING FOR '..miss..(miss==1 and ' PLAYER' or ' PLAYERS'),false end
  elseif role=='guest' and G.rdyMe then big,sel=G.rdyWait and 'READY  |  SENDING YOUR LOADOUT' or 'READY  |  THE HOST STARTS THE MATCH',false end
  if role=='guest' then local sq=0 for _,m in ipairs(L) do if m.me then sq=m.sq or 0 end end   -- [dmzguest] with the host or an own squad
   G.ubtn(o,'WZMReadySquad',(sq==0 and 'SQUAD 1, WITH THE HOST' or 'SQUAD '..(sq+1))..'  |  CHANGE',0,226,680,62,false,function() G.squadNext() end) end
  G.ubtn(o,'WZMReadyBack',role=='guest' and 'CLOSE' or 'BACK',-680,324,310,76,false,function() G.readyClose('back') end)
  do local st,say,lab=G.readyOp() if st and not G.rdyMe then big,sel=lab,st~=2 ut(o,say,0,294,680,24,#say>60 and 16 or 19,'l',C.rd) end end   -- [dmzop]
  G.ubtn(o,'WZMReadyGo',big,0,324,680,76,sel,function() G.readyPress() end,30)
 end
 -- the host's match is about to load: how long the menu waits for it before it may say that the host left the lobby. Measured 2026-12-23:
 -- 19 s to the match screen on a fast phone for Verdansk, so 25 s for everything was too tight for a slower one
 function G.rdyEndSet() local v=G.lobbyView G.rdyEndAt=os.time() G.rdyEndS=(v and v.map=='mp_mgl_verdansk') and 60 or 40 end
 function G.readyTick()
  if G.rdySent==nil then G.rdySent='' G.pending[#G.pending+1]='lan:lobby_ready=' end   -- a new Lua state: no answer left from before
  local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end) if ig then return end
  local guest=G.lobbyNow and G.lobbyNow.role=='guest' local hr=guest and G.lobbyView and G.lobbyView.rdy or 0
  if hr==0 then hr=nil end
  if hr~=G.rdyHost then G.rdyHost=hr pcall(G.scNav) pcall(G.scRedraw) end
  if guest then
   if hr and hr~=G.rdyAway and (not G.rdyOn or G.rdyRound~=hr) then   -- the host is on the ready screen: so are we
    if G.topName~='MainMenuMobile' then if (G.tkN or 0)-(G.rdyPull or -99)>15 then G.rdyPull=G.tkN or 0 if G.loRoot then pcall(G.loLeave) end end return end
    for _,f in ipairs({'close','lanClose','laClose','opClose','bkClose','playClose'}) do if type(G[f])=='function' then pcall(G[f]) end end
    G.readyOpen('the host is on the ready screen')
   elseif not hr and G.rdyOn then G.rdyEndSet() G.readyClose('the host left the ready screen') end
   if hr then G.rdyEndAt=nil end
   if not hr then G.rdyAway=nil end
  elseif G.rdyOn and (G.rdyGuest or not G.isDMZ()) then G.rdyGuest=false G.readyClose('lobby changed') end
  if G.rdyOn and not guest then G.squadSend() end
  if not G.rdyOn or G.topName~='MainMenuMobile' or not G.pcRoot then return end
  if G.playOverlay then if G.playKind=='ready' and (G.tkN or 0)%3==0 and G.readySig()~=G.rdySig then G.readyShow() end return end
  if G.overlay or G.lanOverlay or G.laRoot or G.opRoot or G.bkRoot or G.loRoot or G.lnRoot or G.lobbyDlg or G.loWant then return end
  G.readyShow()   -- back from the stash page or the Gunsmith
 end
 function G.hubKey() if G.isDMZ() then return 'dmz' end   -- [ui2] which main menu: the side, for a guest the host's map
  local lab=(G.lobbyLab and G.lobbyLab()) or labSel() return lab and isMPMap(lab.selectedMap) and 'mp' or 'wz' end
 function G.pcLobbyUpdate(force)
  local h=G.pcLobbyHolder; if not h then return end
  G.pcLobbyN=(G.pcLobbyN or 0)+1
  if not force and G.pcLobbyN%5~=0 then return end
  local list=lobbyMembers() local key=G.pcHubSec or G.hubKey() local lab=(G.lobbyLab and G.lobbyLab()) or labSel() or {}
  local ffa=false if key=='mp' then for _,m in ipairs(rawget(_G,'ProjectWZMMPModes') or {}) do if m.ref==lab.mpMode and m.ffa then ffa=true end end end
  local a,b=0,0 if key=='mp' then a,b=teamBots(lab) end
  local host=G.lobbyLab and G.lobbyLab() and G.lobbySide and G.lobbySide() or G.side()   -- the bots next to the host / against them
  local sig=key..tostring(ffa)..a..','..b..','..tostring(host)..G.side()..tostring(lab.squadSize)..#list..':' for _,m in ipairs(list) do sig=sig..m.name..(m.host and '*' or '')..tostring(m.side)..'|' end
  if sig==G.pcLobbySig and not force then return end
  G.pcLobbySig=sig
  local c=h:getFirstChild() while c do local nx=c:getNextSibling() pcall(function()c:RemoveFromParent()end) c=nx end
  local C,ut=G.UC,G.ut local y=-420 local X,W=544,360
  local nav=G.navItems[G.pcHubO] if nav then for i=#nav,1,-1 do if tostring(nav[i].id):find('^WZMPcSide') then table.remove(nav,i) end end end
  local function head(t,r) G.uhead(h,t,X,y,W,r) y=y+36 end
  local function line(m) rect(h,X,y,W,60,C.card,0.94) ut(h,string.upper(m.name),X+20,y+16,220,30,24,'l',C.wh)
   if m.host and #list>1 then ut(h,'HOST',X+20,y+18,W-40,26,19,'r',C.ye) elseif m.me and m.name~='YOU' then ut(h,'YOU',X+20,y+18,W-40,26,19,'r',C.gr) end y=y+68 end
  local function soft(t) rect(h,X,y,W,60,C.card,0.6) ut(h,t,X+20,y+17,W-40,28,22,'l',C.dim) y=y+68 end
  if key=='mp' and not ffa then
   for _,s in ipairs({G.side(),1-G.side()}) do local y0=y local n=0 for _,m in ipairs(list) do if (m.side or G.side())==s then n=n+1 end end
    local bots=s==host and a or b head(G.SIDES[s],s~=G.side() and 'CLICK TO SWITCH' or (n+bots)..' PLAYERS')
    for _,m in ipairs(list) do if (m.side or G.side())==s then line(m) end end
    soft(bots==0 and 'NO BOTS' or bots..(bots==1 and ' BOT' or ' BOTS')) y=y+22
    if s~=G.side() then local ss=s local e=LUI.UIButton.new() e.id='WZMPcSide'..s e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,X*_1080p,(X+W)*_1080p,y0*_1080p,(y-30)*_1080p)
     local function act() if G.side()~=ss then G.sideSet(ss) end end
     e:registerEventHandler('button_action',function() act() return true end) e:registerEventHandler('button_action_disable',function() act() return true end) h:addElement(e)
     G.navAdd(G.pcHubO,e.id,X,y0,W,y-30-y0,act) end end
  else
   head('LOBBY',#list..(#list==1 and ' PLAYER' or ' PLAYERS'))
   for _,m in ipairs(list) do line(m) end
   if ffa then soft((a+b)..' BOTS') elseif key=='dmz' and #list==1 then soft('FRIENDS CAN JOIN: ONLINE') end
  end
 end
 -- [side] switched (the list, X / T, the BOTS page): the two sides are drawn again
 function G.pcSideUpdate()
  G.pcSideSec=G.section and G.section() G.pcSideShown=G.side() G.pcSidePad=type(G.cfg)=='table' and G.cfg.pad_connected or nil
  pcall(G.pcLobbyUpdate,true)
 end
 -- ===== [lobby] (2026-12-05) LOBBY: the host's match settings on the guests' menus + a disconnect dialog ===================
 -- (_side_work/COORD.md "lobby agent"; PC and Android, LAN and internet play, PC <-> phone)
 -- Who we are in a lobby party (alwaysLoaded.activeParty.members.<i>; memberIndex 0 = the host; players have 64-bit ids,
 -- the bots of the last match 32-bit ones): G.lobbyRole() -> 'solo' | 'host' | 'guest', the players, the host's row, ours.
 -- HOST SETTINGS: the host sends its settings with lan:lobby_set=<payload>; runtime/lab_offline.c (PC) and
 -- tools/android/wzm_android.js (Android) put them into the host's LAN answer (inforesponse, key wzm). A guest asks every 2 s
 -- (lan:lobby_poll, a quiet LAN search: home network, JOIN BY IP and internet play) and reads cfg.lobby_infos
 -- {'<age s>|<hostname>|<payload>'}. Its main menu (MAP / MODE / BOTS / RULES cards and pages, LAN PLAY page) then shows the
 -- host's values read-only ("SET BY THE HOST"); its own saved settings are never written and are back once it leaves.
 -- Payload v1, ':' separated: 1:map:mode:squad:host side (0/1):host side bots:other side bots:difficulty host side:
 --   difficulty other side:BR bots:BR difficulty:13 rules (',' separated, -1 = the mode's own):host xuid
 -- DISCONNECT: a guest whose lobby is gone (the host left / closed it, connection lost; also when the host quits during a
 -- match) gets DISCONNECTED FROM LOBBY + the reason + OK on the main menu (touch, click, A / B); the game's own error popup
 -- for it is replaced. A host gets a short notice when a player leaves. Not when we leave ourselves (LEAVE LOBBY, STOP
 -- HOSTING, joining another game). The last lobby is also kept natively (lan:lobby_mem / cfg.lobby_mem): a new Lua state
 -- after the match still knows it.
 G.LOBBY_V=1
 function G.lobbyNorm(s) local t=tostring(s or ''):gsub('%(.*$','') t=t:gsub('^%s+',''):gsub('%s+$','') return string.lower(t) end
 function G.lobbyX(x) if x==nil then return '' end return (tostring(x):gsub('[^%w%.]','')) end
 function G.lobbyScan()
  local n=0 pcall(function() n=tonumber(Lobby.GetCurrentNumLobbyMembers(0)) or 0 end)
  local humans,me,host={},nil,nil
  local function v(i,f) local ok,r=pcall(function() return LUI.DataSourceInGlobalModel.new('alwaysLoaded.activeParty.members.'..i..'.'..f):GetValue(0) end) if ok then return r end end
  for i=0,math.min(n,18)-1 do
   local xuid=tonumber(v(i,'xuid'))
   if xuid and xuid>=4294967296 then
    local name=tostring(v(i,'gamertag') or ''):gsub('%(.*$','')
    if name~='' and not name:find('xhash',1,true) and name:sub(1,1)~='@' then
     local m={name=name,idx=tonumber(v(i,'memberIndex')),xuid=xuid,me=(v(i,'isMyPlayer')==true)}
     humans[#humans+1]=m
     if m.me then me=m end
     if m.idx==0 then host=m end
    end
   end
  end
  return humans,me,host
 end
 function G.lobbySig(humans) local t={} for _,m in ipairs(humans) do t[#t+1]=G.lobbyX(m.xuid) end table.sort(t) return table.concat(t,',') end
 function G.lobbyRole()
  local humans,me,host=G.lobbyScan()
  -- after a disconnect the game can keep the old member list for minutes (host gone, nobody removed it): until that list
  -- changes it counts as being alone
  if G.lobbyDeadSig and #humans>1 then
   if G.lobbySig(humans)==G.lobbyDeadSig then return 'solo',{me},me,me end
   G.lobbyDeadSig=nil
  end
  if #humans<=1 then return 'solo',humans,host,me end
  if me and host then return (me==host) and 'host' or 'guest',humans,host,me end
  if G.lan and G.lan.hosting and not G.lan.joined then return 'host',humans,host,me end   -- no isMyPlayer: our own LAN state
  return 'guest',humans,host,me
 end
 -- [kick] (2026-12-10) the lobby host's MAX PLAYERS (setting lobby_max_players, 2..12) and KICK (ONLINE page while hosting).
 -- lan:lobby_kick=<slot>:<id> runs the game's own party kick (runtime/lab_offline.c / tools/android/wzm_android.js); the
 -- guest is dropped from the lobby. Players over the limit are removed by the host, the highest slots (the last to join)
 -- first, once the limit has not been changed for 3 s (so stepping it down with < does not remove anyone on the way).
 function G.lobbyMax() local c=type(G.cfg)=='table' and tonumber(G.cfg.lobby_max_players) or 12 return math.max(2,math.min(12,math.floor(c or 12))) end
 function G.lobbyKick(m,why)
  if type(m)~='table' or not tonumber(m.idx) or m.idx<1 or m.me then return false end
  G.lobbyKicked=G.lobbyKicked or {}
  local now=os.time() local k=G.lobbyX(m.xuid)
  local last=G.lobbyKicked[k]
  if last and now-last.t<4 then return false end
  G.lobbyKicked[k]={t=now,name=m.name}
  local id='' pcall(function() id=string.format('%.17g',m.xuid) end)
  G.pending[#G.pending+1]='lan:lobby_kick='..math.floor(m.idx)..':'..id
  G.log[#G.log+1]='log:lobby: kick '..tostring(m.name)..' (slot '..tostring(m.idx)..', '..tostring(why)..')'
  return true
 end
 function G.lobbyWasKicked(nm) for _,e in pairs(G.lobbyKicked or {}) do if e.name==nm and os.time()-e.t<30 then return true end end return false end
 -- [havoc] our own pick is Havoc and the start would really run it (defaultLua.lua state.havoc)
 function G.isHavoc(lab) local f=rawget(_G,'ProjectWZMPCMode') return tonumber(lab.brResurgence)==4 and lab.selectedMap=='mp_mgl_escape4' and type(f)=='function' and f('ProjectWZMHavocTest') and true or false end
 -- the host's settings as sent (from the Lab's local-play selection and the [rules] settings)
 function G.lobbyPayload(hostRow)
  local lab=labSel() if not lab then return '' end
  local a,o=teamBots(lab)
  local br=lab.selectedMap=='mp_mgl_verdansk' and lab.botsVerdansk or lab.botsRebirth
  local rules={} for _,r in ipairs(G.RULES) do local v=G.ruleValue(r) rules[#rules+1]=v and tostring(math.floor(v)) or '-1' end
  local function f(v) return (tostring(v==nil and '' or v):gsub('[^%w_%-%.]','')) end
  return table.concat({G.LOBBY_V,f(lab.selectedMap),f(lab.mpMode),f(lab.squadSize or 2),G.side(),f(a),f(o),
   f(tonumber(lab.botDifficultyAllies) or lab.botDifficulty or 0),f(tonumber(lab.botDifficultyOpponents) or lab.botDifficulty or 0),
   f(G.isDMZ() and G.dmzBots() or type(br)=='number' and br or 31),f(tonumber(lab.brDifficulty) or 4),table.concat(rules,','),G.lobbyX(hostRow and hostRow.xuid),f(((tonumber(lab.brResurgence) or 1)==3 or G.isHavoc(lab) or ProjectWZMBRMode(lab.brResurgence)) and lab.brResurgence or (tonumber(lab.brResurgence) or 1)~=0 and 1 or 0),G.rdyOn and G.rdyRound or 0,G.rdyOn and G.readyIds() or '',G.mapMood(lab.selectedMap,true)},':')   -- [zxp] 3 = Zombie Royale, [havoc] 4 = Havoc (an older guest plays it as Resurgence, without the bar)
 end
 -- [rain] a map's time and weather: 0 day, 1 rain, 2 night (Luka 2026-12-19), 3 snow ([wintermaps] Luka 2026-12-22); a guest sees the host's
 G.MOODS={mp_mgl_escape4={key='rebirth_rain',{0,'DAY'},{1,'RAIN'},{2,'NIGHT'},{3,'SNOW'}},mp_mgl_verdansk={key='verdansk_snow',{0,'DAY'},{3,'SNOW'}}}
 -- [season] 24 December to 5 January (cfg.winter_season, once per start; Luka 2026-12-23): DAY is the snowy map (mood 3 for us and our
 -- guests) and there is no SNOW. The setting stays 0, so DAY is the normal day again afterwards. Without the snow files DAY stays as it is.
 function G.snowFiles(map) return G.MOODS[map]~=nil and tonumber(G.cfg[map=='mp_mgl_escape4' and 'snow_rebirth' or 'snow_verdansk'])==1 end
 function G.winterDay(map) return tonumber(G.cfg.winter_season)==1 and G.snowFiles(map) end
 function G.moodList(map) local ms=G.MOODS[map] if not ms then return nil end   -- [wintermaps] SNOW only where its files are (or the host has it on)
  local v=G.lobbyView if not (v and v.map==map) then v=nil end
  if tonumber(G.cfg.winter_season)==1 and (G.winterDay(map) or v and v.mood==3) then local d=3 if v and v.mood==0 then d=0 end
   local t={key=ms.key,day=true} for _,m in ipairs(ms) do if m[1]==0 then t[#t+1]={d,'DAY'} elseif m[1]~=3 then t[#t+1]=m end end return t end
  if tonumber(G.cfg[map=='mp_mgl_escape4' and 'snow_rebirth' or 'snow_verdansk'])==1 or G.lobbyView and G.mapMood(map)==3 then return ms end
  local t={key=ms.key} for _,m in ipairs(ms) do if m[1]~=3 then t[#t+1]=m end end return #t>1 and t or nil end
 function G.mapMood(map,own) local v=not own and G.lobbyView if v and v.map==map then return v.mood end
  if map=='mp_mgl_verdansk' then return (tonumber(G.cfg.verdansk_snow)==1 or G.winterDay(map)) and 3 or 0 end
  local m=tonumber(G.cfg.rebirth_rain) or -1 if m<=0 and G.winterDay(map) then return 3 end if m<0 then return G.isDMZ() and 1 or 0 end   -- never picked: day, rain in DMZ (Luka 2026-12-18)
  return (m==0 or m==2 or m==3) and m or 1 end
 function G.dmzBots() local b=rawget(_G,'ProjectWZMBRBots') or {} local lab=labSel()   -- DMZ: always the most (Luka 2026-12-18)
  if lab and lab.selectedMap=='mp_mgl_verdansk' then return math.min(b.mp_mgl_verdansk or 99,99) end return b.mp_mgl_escape4 or 64 end   -- Verdansk: 33 grunt trios (CPU)
 function G.readyIds() local t={} local _,L=G.readyList() for _,m in ipairs(L) do t[#t+1]=(m.idx or 0)..'.'..(m.sq or 0)..(m.ready and 'r' or '') end return table.concat(t,',') end   -- [ready] <place>.<squad>[r = ready], for the guests' lists
 function G.isMPMapG(ref) for _,m in ipairs(rawget(_G,'ProjectWZMMPMaps') or {}) do if m.ref==ref then return true end end return ref=='mp_mgl_nuketown' and rawget(_G,'ProjectWZMNukeWinter')==true end
 function G.lobbyParse(p)
  local t={} for v in (tostring(p)..':'):gmatch('([^:]*):') do t[#t+1]=v end
  if tonumber(t[1])~=1 or #t<13 then return nil end
  local rules={} local i=0
  for v in (t[12]..','):gmatch('([^,]*),') do i=i+1 local r=G.RULES[i] local n=tonumber(v) if r and n and n>=0 then rules[r.key]=n end end
  local ids={} for v in (tostring(t[16] or '')..','):gmatch('([^,]*),') do local i,q,r=v:match('^(%d+)%.(%d)(r?)$') if i then ids[i]={sq=tonumber(q),rd=r=='r'} end end   -- [ready]
  return {rdy=tonumber(t[15]) or 0,rdyIds=ids,map=t[2],mode=t[3],squad=tonumber(t[4]) or 2,side=(tonumber(t[5])==1) and 1 or 0,a=tonumber(t[6]) or 0,o=tonumber(t[7]) or 0,
   da=tonumber(t[8]) or 0,dop=tonumber(t[9]) or 0,br=tonumber(t[10]) or 31,brd=tonumber(t[11]) or 4,rules=rules,x=t[13] or '',res=tonumber(t[14]) or 1,mood=tonumber(t[17]) or 1,raw=tostring(p)}
 end
 -- the host's settings as a (read-only) Lab selection for the menus, or nil when we show our own
 function G.lobbyLab()
  local v=G.lobbyView if not v then return nil end
  if not v.lab then
   v.lab={selectedMap=v.map,mpMode=v.mode,squadSize=v.squad,botsAllies=v.a,botsOpponents=v.o,botsMP=math.max(1,v.a+v.o),
    botDifficultyAllies=v.da,botDifficultyOpponents=v.dop,botDifficulty=isMPMap(v.map) and v.dop or math.min(v.brd,3),brDifficulty=v.brd,brResurgence=v.res,botsVerdansk=v.br,botsRebirth=v.br}
  end
  return v.lab
 end
 function G.lobbySide() local v=G.lobbyView if v then return v.side end return G.side() end
 function G.ruleShown(r) local v=G.lobbyView if v then local n=v.rules[r.key] if r.own and n==0 then n=nil end return n end return G.ruleValue(r) end
 function G.lobbyHostLabel() local h=G.lobbyViewHost return 'SET BY THE HOST'..((h and h~='') and (' ('..string.upper(h)..')') or '') end
 -- pages that show the settings follow a change of the host's settings (or their end)
 function G.lobbyRefresh(why)
  G.log[#G.log+1]='log:lobby: '..why
  if G.playOverlay and G.playKind=='ready' then pcall(G.readyShow)
  elseif G.playOverlay and G.playParent and G.playKind then pcall(G.playOpen,G.playParent,G.playKind) end
  if G.lanOverlay then pcall(G.lanRefresh) end
 end
 -- the PC main menu's play cards: header "SET BY THE HOST (NAME)" while they show the host's settings
 function G.lobbyHubRefresh()
  local e=G.pcPlayHdr if not e then return end
  local v=G.lobbyView and G.lobbyHostLabel() or ''
  if v~=G.pcPlayHdrV then G.pcPlayHdrV=v pcall(function() e:setText(v) end) pcall(e.SetRGBFromInt,e,ACCENT) end
 end
 -- we leave on purpose (LEAVE LOBBY, STOP HOSTING, HOST again, joining another game): no dialog, the kept lobby is dropped
 function G.lobbyLeft(why)
  -- (2026-12-05 leave lobby) xstopprivateparty alone left a guest in the host's lobby party and kept the host's lobby open:
  -- STOP HOSTING closes the lobby party (xstopprivatematchlobby: the guests are told at once and get the DISCONNECTED dialog,
  -- the host's list is a fresh solo one); LEAVE LOBBY of a guest leaves it like the game's own leave command (lan:lobby_leave,
  -- lab_offline.c / wzm_android.js: the host is told, its list drops us). HOST / joining another game from a lobby: leave first.
  if why=='lanStop' or why=='lanHost' or why=='lanJoin' then
   local role=G.lobbyNow and G.lobbyNow.role
   if why=='lanStop' and ((G.lan.hosting and not G.lan.joined) or role=='host') then
    local ok,err=pcall(lanExec,'xstopprivatematchlobby') G.log[#G.log+1]='log:lobby: lobby closed (xstopprivatematchlobby '..tostring(ok)..(ok and '' or (' '..tostring(err)))..')'
   end
   G.pending[#G.pending+1]=why=='lanJoin' and 'lan:lobby_leave_join' or 'lan:lobby_leave'   -- native: only acts when we are a guest in a lobby (_join: not while a join is under way)
   G.lobbyDeadSig=nil
   if why=='lanStop' then G.lobbyFixPriv=os.time() end   -- then our own private party must be up again (G.lobbyTick)
  end
  if why~='lanJoin' then G.lanJoinAt=nil end   -- [rejoin] left on purpose: the next JOIN is free at once
  G.lobbyBye=os.time() G.lobbyPrev=false G.lobbyMemSent='' G.pending[#G.pending+1]='lan:lobby_mem=' G.lobbyAnswers=nil G.lobbyViewAt=nil G.lobbySilent=nil
  if G.lobbyView then G.lobbyView=nil pcall(G.lobbyRefresh,'left the lobby ('..tostring(why)..')') end
 end
 for _,f in ipairs({'lanStop','lanJoin','lanHost'}) do local real=G[f] if type(real)=='function' then G[f]=function(...)
  if f=='lanHost' and G.bo6Wait('HOST') then G.lan.status=G.BO6W pcall(G.lanRefresh) return false end   -- [bo6again]
  pcall(G.lobbyLeft,f) return real(...) end end end
 -- [channel] joining a found game of another version (LAN list, JOIN BY IP, internet play: all join from the search's list)
 -- is refused here, before the current lobby is left: an older host doesn't know the rule. The host side: G.wzvKick.
 do local real=G.lanJoin G.lanJoin=function(i,name,...)
  if G.bo6Wait('JOIN') then G.lan.status=G.BO6W pcall(G.lanRefresh) return false end   -- [bo6again] before anything is left
  local info=G.lan and G.lan.list and G.lan.list[i]
  -- [rejoin] (2026-12-23, online round) before the current lobby is left: no second join while one is under way or a match runs
  -- (it crashed), and no try that can't work: a raid takes its players only from the READY screen (loadout and squad reach the
  -- host there), and a running match with every place taken. The flag islobby is the host's party "awake": 0 while its match runs. In
  -- the lobby after a match the numbers are still the old match's (66 of 66), so they count only while it runs.
  local busy=type(G.cfg)=='table' and tonumber(G.cfg.lan_busy) or 0
  if busy>0 then
   G.log[#G.log+1]='log:lobby: join refused: '..tostring(name)..': '..(busy==2 and 'already in a match' or 'a join is under way')
   G.lan.status=busy==2 and 'YOU ARE ALREADY IN A MATCH. LEAVE IT FIRST.' or 'STILL JOINING. ONE MOMENT...' pcall(G.lanRefresh) return false
  end
  -- (2026-12-23) cfg.lan_busy is up to a second old: a quick second press left the lobby it was just joining, and then the join was
  -- refused natively. Our own clock for the first seconds, and no join into the lobby we are in.
  local ago=os.time()-(G.lanJoinAt or 0)
  if ago>=0 and ago<4 then
   G.log[#G.log+1]='log:lobby: join refused: '..tostring(name)..': pressed again after '..ago..' s'
   G.lan.status='STILL JOINING. ONE MOMENT...' pcall(G.lanRefresh) return false
  end
  local now=G.lobbyNow
  if now and now.role=='guest' and not G.lobbySilent and now.host and string.lower(tostring(now.host))==string.lower(tostring(name)) then   -- the whole name: unnamed phones differ only in its end
   G.log[#G.log+1]='log:lobby: join refused: '..tostring(name)..': already in that lobby'
   G.lan.status='YOU ARE ALREADY IN THIS LOBBY.' pcall(G.lanRefresh) return false
  end
  local ok,why,todo=G.wzvFits(info)
  if ok then
   local no,sub=G.joinNo(info) if not no then no,sub=G.joinNoMap(name) end   -- [nomap]
   if not no then G.lanJoinAt=os.time() pcall(G.joinMode,info) return real(i,name,...) end
   G.log[#G.log+1]='log:lobby: join refused: '..tostring(name)..': '..no
   G.lan.joined=nil G.lan.status=no
   pcall(G.lobbyDlgShow,{title='CAN\'T JOIN '..string.upper(tostring(name or 'THIS GAME')),why=no,sub=sub,notice=true,secs=600,t=os.time()})
   pcall(G.lanRefresh) return false
  end
  G.log[#G.log+1]='log:lobby: join refused: '..tostring(name)..' runs version '..tostring(tostring(info or ''):match('|wzv|([^|]*)') or 'none')..', ours '..tostring(G.wzvMine())
  G.lan.joined=nil G.lan.status=why
  local bo=G.bo6Can(G.wzvBase(tostring(info or ''):match('|wzv|([^|]*)')))   -- [bo6onoff]
  if bo then pcall(G.bo6Ask,bo,'CAN\'T JOIN '..string.upper(tostring(name or 'THIS GAME')),why) pcall(G.lanRefresh) return false end
  pcall(G.lobbyDlgShow,{title='CAN\'T JOIN '..string.upper(tostring(name or 'THIS GAME')),why=why,sub=todo or 'YOU CAN ONLY PLAY WITH PLAYERS ON THE SAME VERSION.',notice=true,secs=600,t=os.time()})
  pcall(G.lanRefresh) return false
 end end
 -- the host: lobby members whose search request had another version tag, or none, are removed (cfg.lobby_vers, the last
 -- search of each player by gamertag; only on evidence, a member without a known search stays)
 function G.wzvKick(cfg,humans)
  local mine=G.wzvBase(G.wzvMine()) if not mine then return end
  local vs={} for _,e in ipairs(type(cfg)=='table' and type(cfg.lobby_vers)=='table' and cfg.lobby_vers or {}) do
   local age,who,v=tostring(e):match('^(%d+)|(.*)|([^|]*)$')
   -- names are compared as G.lobbyNorm gives them (cut at "(": every unnamed phone is "androiduser"): one search with our
   -- version under a name keeps that name (a wrong-version player of the same name may stay, the better mistake)
   if who and tonumber(age)<=30 then local k=G.lobbyNorm(who) if vs[k]==nil or G.wzvBase(v)==mine then vs[k]=v end end end
  for _,m in ipairs(humans or {}) do if not m.me and (tonumber(m.idx) or 0)>0 then
   local v=vs[G.lobbyNorm(m.name)]
   if v~=nil and G.wzvBase(v)~=mine and G.lobbyKick(m,'version '..(v~='' and v or 'none')..', ours '..mine) then
    G.log[#G.log+1]='log:lobby: removed '..tostring(m.name)..': version '..(v~='' and v or 'none')..', ours '..mine
    local why=G.wzvWhy(G.wzvBase(v)):gsub('^THIS GAME','THEIR GAME')
    local sub='YOU CAN ONLY PLAY WITH PLAYERS ON THE SAME VERSION.'
    if G.bo6Only and G.bo6Only(G.wzvBase(v)) then local _,_,ms=G.wzvSplit(mine) local _,_,hs=G.wzvSplit(G.wzvBase(v))
     sub=hs=='' and 'SET BO6 GUNS TO OFF, THEN YOU CAN PLAY TOGETHER.' or ms=='' and 'THEY HAVE TO SET BO6 GUNS TO OFF.' or 'IT WORKS WITH BO6 GUNS OFF ON BOTH SIDES.' end
    pcall(G.lobbyDlgShow,{title=string.upper(tostring(m.name))..' WAS REMOVED',why=why,sub=sub,notice=true,t=os.time()})
   end
  end end
 end
 -- the dialog (on top of the current menu, modal: the controller only has OK; touch / click OK, A / B / Start close it)
 function G.lobbyDlgClose(why)
  local d=G.lobbyDlg G.lobbyDlg=nil G.navFocus.lobby=nil
  if d and d.done then pcall(d.done) end
  if d and d.root then pcall(function() d.root:RemoveFromParent() end) end
  if d and why then G.log[#G.log+1]='log:lobby: dialog closed ('..tostring(why)..')' end
 end
 function G.lobbyDlgAct()   -- the question is answered; not by the press that opened it (JOIN pressed twice)
  local d=G.lobbyDlg if not (d and d.act) or os.time()-(d.t or 0)<1 then return end
  G.lobbyDlgClose(d.act.label) local ok,e=pcall(d.act.go) if not ok then G.log[#G.log+1]='log:lobby: dialog error '..tostring(e) end end
 function G.lobbyDlgShow(d)
  local top=topMenu() local parent=top and top.menu
  if not parent then return false end
  if G.lobbyDlg and G.lobbyDlg.root then pcall(function() G.lobbyDlg.root:RemoveFromParent() end) end
  local o=LUI.UIButton.new();o.id='WZMLobbyDialog';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
  G.navItems[o]={}
  rect(o,-1600,-900,3200,1800,0,d.notice and 0.5 or 0.78)
  local h=d.detail and 420 or 380
  rect(o,-480,-200,960,h,DARK,0.98);rect(o,-480,-200,960,6,ACCENT,1)
  colored(text(o,d.title,-440,-168,880,50,44,true),16777215)
  colored(text(o,d.why,-440,-96,880,36,30,true),ACCENT)
  if d.sub then colored(text(o,d.sub,-440,-44,880,28,22,true),GREY) end
  if d.detail then colored(text(o,d.detail,-440,-8,880,26,20,true),GREY) end
  local by=(d.detail and 100) or 80
  if d.act then   -- [bo6onoff] a question: A / the yellow button does it, B leaves it
   button(o,'WZMLobbyOk',d.act.label,-430,by,460,76,true,function() G.lobbyDlgAct() end,32)
   button(o,'WZMLobbyNo','LATER',50,by,380,76,false,function() G.lobbyDlgClose('later') end,32)
   colored(text(o,'A  '..d.act.label..'     B  LATER',-440,by+86,880,24,18,false),GREY)
  else
  button(o,'WZMLobbyOk','OK',-160,by,320,76,true,function() G.lobbyDlgClose('ok') end,32)
  colored(text(o,'A / B  OK',-440,by+86,880,24,18,false),GREY)
  end
  o:registerEventHandler('button_secondary',function() G.lobbyDlgClose('back') return true end)
  parent:addElement(o)
  d.root=o d.top=top.name d.menuEl=parent d.shownAt=os.time() d.t=d.t or os.time()
  G.lobbyDlg=d G.navFocus.lobby='WZMLobbyOk'
  if not d.logged then d.logged=true G.log[#G.log+1]='log:lobby: dialog '..d.title..' - '..d.why..(d.detail and (' ('..d.detail..')') or '') end
  return true
 end
 -- the game's own error popups while we are (or just were) a guest in a lobby: ours instead (out of a match only)
 function G.lobbyGuestCtx()
  if G.lobbyNow and G.lobbyNow.role=='guest' then return true end
  if G.lobbyPrev and G.lobbyPrev.role=='guest' then return true end
  return G.lobbyGuestAt~=nil and os.time()-G.lobbyGuestAt<120
 end
 function G.lobbyErrHook(src,...)
  local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end)
  local parts={}
  for i=1,select('#',...) do local a=select(i,...)
   if type(a)=='string' and a~='' then
    local s=a pcall(function() local l=Engine.Localize(a) if type(l)=='string' and l~='' then s=l end end)
    parts[#parts+1]=s
   end
  end
  local msg=table.concat(parts,' / '):gsub('[%c]',' ')
  local take=(not ig) and G.lobbyGuestCtx()
  G.log[#G.log+1]='log:lobby: game error popup ('..src..', '..(take and 'replaced' or 'shown')..'): '..msg:sub(1,200)
  if take then G.lobbyErr={t=os.time(),msg=msg} end
  return take
 end
 function G.lobbyHooks()
  local FM=LUI.FlowManager
  if type(FM)=='table' and not rawget(FM,'_wzmLobbyEP') and type(FM.RequestErrorPopup)=='function' then
   local real=FM.RequestErrorPopup rawset(FM,'_wzmLobbyEP',real)
   FM.RequestErrorPopup=function(...) local g=rawget(_G,'ProjectWZMGfx') if g and g.lobbyErrHook then local ok,skip=pcall(g.lobbyErrHook,'RequestErrorPopup',...) if ok and skip then return end end return real(...) end
  end
  local P=LUI.MobileErrorMessagePopupPresenter
  if type(P)=='table' and not rawget(P,'_wzmLobbySM') and type(P.ShowMessage)=='function' then
   local real=P.ShowMessage rawset(P,'_wzmLobbySM',real)
   P.ShowMessage=function(self,...) local g=rawget(_G,'ProjectWZMGfx') if g and g.lobbyErrHook then local ok,skip=pcall(g.lobbyErrHook,'ShowMessage',...) if ok and skip then return end end return real(self,...) end
  end
  -- the dialog takes the controller while it is up (re-applied if a page block replaces G.navRoot / G.navEvent)
  if G.navRoot~=G.lobbyNavRootW then local prev=G.navRoot G.lobbyNavRootW=function(...) local d=G.lobbyDlg if d and d.root then return d.root,'lobby' end return prev(...) end G.navRoot=G.lobbyNavRootW end
  if G.navEvent~=G.lobbyNavEventW then local prev=G.navEvent G.lobbyNavEventW=function(k,...) local d=G.lobbyDlg if d and d.root then if k=='A' and d.act then G.lobbyDlgAct() elseif k=='A' or k=='B' or k=='S' then G.lobbyDlgClose('controller '..tostring(k)) end return end return prev(k,...) end G.navEvent=G.lobbyNavEventW end
 end
 -- every tick (G.tick); the work about once a second
 function G.lobbyTick(cfg,name)
  G.lobbyN=(G.lobbyN or 0)+1
  pcall(G.lobbyHooks)
  local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end)
  pcall(G.mapTick,ig)   -- [guestmap]
  local d=G.lobbyDlg
  if d and d.root then
   if ig then G.lobbyDlgClose(nil) G.lobbyDlgWait=d
   elseif d.notice and os.time()-d.t>=(d.secs or 8) then G.lobbyDlgClose('timeout')
   else local t=topMenu() if d.top~=name or (t and t.menu and t.menu~=d.menuEl) then G.lobbyDlgShow(d) end end   -- the menu under it changed / was rebuilt: on the new one
  elseif G.lobbyDlgWait and name=='MainMenuMobile' and not ig then local ok,shown=pcall(G.lobbyDlgShow,G.lobbyDlgWait) if ok and shown then G.lobbyDlgWait=nil end end
  -- the game's own error popup (error_popmenu, e.g. NOTICE "Disconnected due to transmission error" / EXIT) after a lobby
  -- we were a guest in: closed, our dialog says it (once a second, out of matches)
  if not ig and G.lobbyN%5==3 and ((d and d.guest) or (G.lobbyDlgWait and G.lobbyDlgWait.guest) or G.lobbyGuestCtx()) then
   local fm=LUI.FlowManager.GetFlowManager(LUI.primaryRoot)
   for _,mi in ipairs(fm and fm.menuInfoStack or {}) do if mi.name=='error_popmenu' then
    local ok=pcall(LUI.FlowManager.RequestLeaveMenuByName,'error_popmenu')
    if not (d and d.guest) then G.lobbyErr={t=os.time(),msg=''} end
    G.log[#G.log+1]='log:lobby: the game\'s error popup (error_popmenu) closed: '..tostring(ok)..', the lobby dialog says it'
    break
   end end
  end
  if G.lobbyN%5~=1 then return end
  -- after LEAVE LOBBY / STOP HOSTING / a disconnect: the player's own private party up again (its member list = just us);
  -- an older build's xstopprivateparty had stopped it, and the menu then kept showing the old lobby
  if G.lobbyFixPriv and os.time()-G.lobbyFixPriv>=1 and type(cfg)=='table' and tonumber(cfg.lobby_act)==0 then
   if tonumber(cfg.lobby_priv)==0 then local ok=pcall(lanExec,'xstartprivateparty') G.log[#G.log+1]='log:lobby: own party started again ('..tostring(ok)..')' end
   G.lobbyFixPriv=nil
  elseif G.lobbyFixPriv and os.time()-G.lobbyFixPriv>10 then G.lobbyFixPriv=nil end
  if ig then G.lobbyMatchAt=os.time() G.lobbySilent=nil if G.lobbyViewAt then G.lobbyViewAt=os.time() end return end   -- (the match may have a Lua state of its own: nothing is decided there)
  -- [lobbykeep] (2026-12-13, user: "make online lobbys not disband after match completion or if the host goes back to the
  -- lobby") back from a match the menus have a new Lua state, and G.lan.hosting was gone: the ONLINE page offered HOST
  -- again, START MATCH took the offline start (which re-creates the party) and the internet list dropped the game. The
  -- native side keeps "we host" (lan:lobby_hosting); while the game's lobby party is still up and ours, we still host.
  if not G.lkRestored and type(cfg)=='table' then
   G.lkRestored=true
   -- (2026-12-22) the lobby party is still asleep from the match: woken, or the next match on it never starts
   if tonumber(cfg.lobby_act)==1 then G.pending[#G.pending+1]='lan:lobby_wake' end
   if tonumber(cfg.lobby_hosting)==1 and not (G.lan and G.lan.hosting) then
    if tonumber(cfg.lobby_act)==1 and tonumber(cfg.lobby_host)==1 then
     G.lan.hosting=true G.lan.kept=true G.lan.joined=nil G.lan.status='HOSTING. OTHER PLAYERS CAN STILL JOIN.'
     G.log[#G.log+1]='log:lobby: still hosting after the match (the lobby is kept)'
    else
     G.pending[#G.pending+1]='lan:lobby_hosting=0'
     G.log[#G.log+1]='log:lobby: the hosted lobby is gone (party active '..tostring(cfg.lobby_act)..', ours '..tostring(cfg.lobby_host)..')'
    end
   end
  end
  -- first evaluation in this Lua state: the lobby we were in, kept natively
  if G.lobbyPrev==nil then
   G.lobbyPrev=false
   local m=type(cfg)=='table' and tostring(cfg.lobby_mem or '') or ''
   local f={} for v in (m..'|'):gmatch('([^|]*)|') do f[#f+1]=v end
   local r,h,x,names=f[1],f[2] or '',f[3] or '',f[4] or ''
   if r=='dead' then   -- a disconnect just before (the game's error popup for it resets the whole Lua): its old list and its dialog
    G.lobbyDeadHost=h G.lobbyDeadSig=x~='' and x or nil
    if names~='' then G.lobbyDlgWait={title='DISCONNECTED FROM LOBBY',why=names,sub='YOU ARE PLAYING ON YOUR OWN AGAIN, WITH YOUR OWN MATCH SETTINGS.',guest=true,t=os.time()} end
    G.log[#G.log+1]='log:lobby: kept from before: '..m
   elseif r=='left' then   -- we left the host's match by LEAVE GAME: our own party again, nothing to tell
    G.lobbyFixPriv=os.time() G.lobbyBye=os.time() G.lan.joined=nil G.lobbyLeftMem=m
    G.log[#G.log+1]='log:lobby: left the match of '..h
   elseif r=='guest' or r=='host' then
    G.lobbyPrev={role=r,host=h,x=x,names={}} for nm in (names..','):gmatch('([^,]*),') do if nm~='' then G.lobbyPrev.names[nm]=true end end
    -- most likely back from a match (its own Lua state): the drops counted since, and the host gets 40 s to answer again
    G.lobbyDrops=tonumber(f[5]) G.lobbyMatchAt=os.time()
    if r=='guest' and f[6]=='1' then G.lobbyAnswers=true G.lobbyViewAt=os.time() end
    G.log[#G.log+1]='log:lobby: kept from before: '..m
   end
   G.lobbyMemSent=m
  end
  local role,humans,host,me=G.lobbyRole()
  G.lobbyNow={role=role,n=#humans,host=host and host.name or nil}
  if role=='host' and name=='MainMenuMobile' and os.time()-(G.lobbyMaxAt or 0)>=3 then   -- [kick] over the limit: the last to join go
   local over=#humans-G.lobbyMax()
   if over>0 then
    local gs={} for _,m in ipairs(humans) do if not m.me and m~=host and (tonumber(m.idx) or 0)>0 then gs[#gs+1]=m end end
    table.sort(gs,function(x,y) return (x.idx or 0)>(y.idx or 0) end)
    for i=1,math.min(over,#gs) do G.lobbyKick(gs[i],'over the limit of '..G.lobbyMax()) end
   end
  end
  if role=='guest' then G.lobbyGuestAt=os.time() end
  -- HOST: our settings for the guests (also while alone, so a guest has them with its first ask)
  local hosting=(role=='host') or (role=='solo' and G.lan and G.lan.hosting and not G.lan.joined)
  local pay=''
  if hosting then local ok,p=pcall(G.lobbyPayload,host or me) if ok then pay=p elseif G.lobbyPayErr~=tostring(p) then G.lobbyPayErr=tostring(p) G.log[#G.log+1]='log:lobby: settings error '..tostring(p) end end
  if pay~=(G.lobbySent or '') then G.lobbySent=pay G.pending[#G.pending+1]='lan:lobby_set='..pay end
  local sec=hosting and G.hostSec() or ''   -- [section] our side in our search answers
  if sec~=G.lobbySecSent then G.lobbySecSent=sec G.pending[#G.pending+1]='lan:lobby_sec='..sec end
  if role=='host' then pcall(G.wzvKick,cfg,humans) end   -- [channel]
  -- [sololist] only a host answers searches, and its guests live on the answers: with guests we host, whatever a rebuilt lobby had said before
  if role=='host' and type(cfg)=='table' and tonumber(cfg.lobby_hosting)==0 and not (G.lobbyBye and os.time()-G.lobbyBye<20) then G.pending[#G.pending+1]='lan:lobby_hosting=1' end
  -- GUEST: ask the host, show its settings
  if role=='guest' then
   -- [stay] (2026-12-23, three devices) also with the LAN or ONLINE page open, every 4 s: the page stays open after JOIN, nobody asked the
   -- host any more, and after 10 s without an answer the guest left its lobby by itself. Not while a join searches (it reads the list).
   local page=G.lanOverlay or G.laRoot
   if page and G.lobbyN%20==1 and not (G.laRoot and G.la and G.la.joining) or not page and (G.lobbyN%10==1 or G.rdyHost) then
    G.pending[#G.pending+1]='lan:lobby_poll' G.lobbyAskAt=page and os.time() or nil end
   local hx=host and G.lobbyX(host.xuid) or nil
   local hn=host and G.lobbyNorm(host.name) or nil
   local best
   for _,e in ipairs(type(cfg)=='table' and type(cfg.lobby_infos)=='table' and cfg.lobby_infos or {}) do
    local age,hname,p=tostring(e):match('^(%d+)|(.*)|([^|]*)$')
    local v=p and G.lobbyParse(p)
    if v and tonumber(age)<=8 and ((hx and v.x~='' and v.x==hx) or (hn and hn~='' and G.lobbyNorm(hname)==hn)) then best=v end
   end
   if best then
    G.lobbyViewAt=os.time() G.lobbyAnswers=true G.lobbySilent=nil
    if not G.lobbyView or G.lobbyView.raw~=best.raw then G.lobbyView=best G.lobbyViewHost=host and host.name pcall(G.lobbyRefresh,'host settings '..best.raw) end
   elseif G.lobbyView and os.time()-(G.lobbyViewAt or 0)>15 then G.lobbyView=nil pcall(G.lobbyRefresh,'host settings no longer coming') end
   -- (2026-12-07, DEV ERROR 6144) the BR sub-mode dvar #x37611a2790a0bf7fe (Resurgence) picks the omnvar tables the game
   -- registers for the match (0x13197b4: omnvars/mp/gametypes/br/omnvars_base + <gametype> + <gametype>_<submode>); the
   -- host sends their CRC and a guest with another set stops at 0x20db0c8 with DEV ERROR 6144 while it loads. The host's
   -- start sets the dvar; a guest kept whatever its own last start left, so it is set here from the host's settings.
   if G.lobbyView then
    local v=G.lobbyView pcall(G.mapNoTell,v)   -- [nomap]
    local want,hm=G.lobbySub(v.map,v.res) G.lobbyHavoc(v.map,v.res)
    if want~=G.lobbySubSet or G.lobbyN%50==1 then
     local ok=G.dvStr('#x37611a2790a0bf7fe',want)
     if want~=G.lobbySubSet then G.log[#G.log+1]='log:lobby: br sub-mode set to the host\'s: '..(want=='' and '(none)' or want)..(ok and '' or ' (dvar setter missing)') end
     G.lobbySubSet=want
    end
    -- (2026-12-07, guest could not loot) the host's BR start also sets the loot tables (defaultLua: item definitions
    -- #x3e38e16d9fbf3fc43 and zone table #x3add02e4fff48882f); a guest never runs that start, so its game had no BR loot
    -- tables for the match. Set the same two here from the host's map (BR maps only; nothing changes for MP).
    if not G.isMPMapG(v.map) and (v.map=='mp_mgl_escape4' or v.map=='mp_mgl_verdansk') then
     local zones='mp/loot/br/'..(v.map=='mp_mgl_verdansk' and 'horizontal' or tonumber(v.res)==3 and 'zxp_mgl' or 'resurgence_mgl')..'/loot_table_zones.csv'   -- [zxp]
     if hm and hm.loot then zones='mp/loot/br/'..hm.loot..'/loot_table_zones.csv' end   -- [moremodes]
     if zones~=G.lobbyLootSet or G.lobbyN%50==1 then
      local ok=false
      for k,f in pairs(Dvar or {}) do if tostring(k):find('e3cb005036e0c0f',1,true) then
       ok=pcall(f,'#x3e38e16d9fbf3fc43','mp/loot/br/horizontal/loot_item_defs.csv') and pcall(f,'#x3add02e4fff48882f',zones) break end end
      if zones~=G.lobbyLootSet then G.log[#G.log+1]='log:lobby: br loot tables set to the host\'s: '..zones..(ok and '' or ' (dvar setter missing)') end
      G.lobbyLootSet=zones
     end
    end
   end
   -- the host answered before and has stopped (judged on the main menu only; 40 s for it to come back after a match). [stay] 30 s, not 10:
   -- a host that is only busy keeps its guests. Closing the lobby is told at once (drop 2015), and the game notices a dead host too late.
   if G.lobbyViewAt and name~='MainMenuMobile' then G.lobbyViewAt=os.time() end
   if G.lobbyViewAt and os.time()-G.lobbyViewAt>((G.lobbyMatchAt and os.time()-G.lobbyMatchAt<60) and 40 or 30) then G.lobbySilent=true end
  elseif G.lobbyView then
   -- (2026-12-23) a Battle Royale start rebuilds the host's lobby for the bots: our list is empty for 8 s and more before the match comes
   -- up. After 1 s it counted as "the host left", and restarting our own party took us out for real. DMZ says so with its ready
   -- screen (G.rdyEndAt), a Warzone host has none: the same wait. Multiplayer starts keep the lobby.
   if not G.isMPMapG(G.lobbyView.map) and os.time()-(G.rdyEndAt or 0)>=(G.rdyEndS or 40) then G.rdyEndSet() end
   G.lobbyView=nil pcall(G.lobbyRefresh,'not a guest any more') end
  -- DISCONNECT: decided on the main menu only, a change must hold for 2 s (party updates come in pieces)
  local names={} local list={} for _,m in ipairs(humans) do names[m.name]=true list[#list+1]=m.name end table.sort(list)
  local prev=G.lobbyPrev
  local bye=G.lobbyBye and os.time()-G.lobbyBye<20
  -- after a match the players come back to the lobby one by one: nothing is decided for 12 s (the lobby of before is
  -- kept), unless the game reported an error
  -- (the host closing its lobby: lobby error 15 at once, cfg.lobby_drop_why 2015, decided without waiting)
  local closed=type(cfg)=='table' and tonumber(cfg.lobby_drop_why)==2015 and G.lobbyDrops~=nil and (tonumber(cfg.lobby_drops) or 0)>G.lobbyDrops
  if G.lobbyMatchAt and os.time()-G.lobbyMatchAt<12 and not (G.lobbyErr and os.time()-G.lobbyErr.t<180) and not closed then G.lobbyPend=nil return end
  -- [ready] (2026-12-23) the host left the ready screen: its raid is most likely loading, and its lobby is rebuilt for the bots, so our
  -- list shows no host for some seconds. No "the host left the lobby" for 40 s (Verdansk 60 s), unless the game reports it (error, new drop).
  if G.rdyEndAt and prev and prev.role=='guest' and os.time()-G.rdyEndAt<(G.rdyEndS or 40) and not closed and not (G.lobbyErr and os.time()-G.lobbyErr.t<180)
   and not (G.lobbyDrops~=nil and type(cfg)=='table' and (tonumber(cfg.lobby_drops) or 0)>G.lobbyDrops) then G.lobbyPend=nil return end
  -- not on the main menu (a menu rebuilt after the game reset its Lua, ...): a changed lobby is decided there, keep the old one
  if name~='MainMenuMobile' and prev and not bye and prev.role~=role then G.lobbyPend=nil return end
  if name=='MainMenuMobile' and prev and not bye then
   local ev=nil
   -- a guest: the party is gone, or the game dropped us (party left with an error / lobby error, cfg.lobby_drops) while
   -- the host no longer answers (or never did: an older host), or the host stopped answering (the game keeps the member
   -- list of a dead lobby for minutes)
   local drops=type(cfg)=='table' and tonumber(cfg.lobby_drops) or 0
   local dropNew=G.lobbyDrops~=nil and drops>G.lobbyDrops
   if prev.role=='guest' and (role~='guest' or G.lobbySilent or closed or (dropNew and not (G.lobbyAnswers and G.lobbyViewAt and os.time()-G.lobbyViewAt<=4))) then
    local err=G.lobbyErr and os.time()-G.lobbyErr.t<180 and G.lobbyErr
    local hn=(prev.host~='' and (' ('..string.upper(prev.host)..')') or '')
    ev={title='DISCONNECTED FROM LOBBY',why=(closed or (role~='guest' and not err and not dropNew)) and ('THE HOST'..hn..' LEFT THE LOBBY') or ('LOST THE CONNECTION TO THE HOST'..hn),
     sub='YOU ARE PLAYING ON YOUR OWN AGAIN, WITH YOUR OWN MATCH SETTINGS.',detail=err and err.msg~='' and string.upper(err.msg):sub(1,90) or nil,guest=true}
   elseif prev.role=='host' then
    local gone={} for nm in pairs(prev.names) do if not names[nm] and not (me and nm==me.name) and not G.lobbyWasKicked(nm) then gone[#gone+1]=string.upper(nm) end end
    table.sort(gone)
    if #gone>0 then ev={title='PLAYER LEFT',why=table.concat(gone,', ')..' LEFT THE LOBBY',sub=(role=='host') and nil or 'YOUR LOBBY IS STILL OPEN FOR OTHERS TO JOIN.',notice=true} end
   end
   if ev then
    local key=ev.title..ev.why
    if G.lobbyPend~=key then G.lobbyPend=key return end   -- wait one more second: still so?
    G.lobbyPend=nil G.lobbyErr=nil
    if ev.guest then   -- home: out of the dead party, our own settings again, the old member list counts as alone
     G.log[#G.log+1]='log:lobby: disconnected (role '..role..', silent '..tostring(G.lobbySilent)..', drops '..tostring(G.lobbyDrops)..' -> '..drops..', why '..tostring(cfg.lobby_drop_why)..')'
     G.lobbyDeadHost=prev.host
     if role=='guest' then G.lobbyDeadSig=G.lobbySig(humans) G.pending[#G.pending+1]='lan:lobby_leave' end
     G.lobbyFixPriv=os.time()
     G.lan.joined=nil G.lan.hosting=false G.lobbyView=nil G.lobbyViewAt=nil G.lobbyAnswers=nil G.lobbySilent=nil
     pcall(G.lobbyRefresh,'disconnected')
     role='solo'
    end
    -- (2026-12-23) the player is starting an own match: they know that they are out of that lobby, no dialog over the loading screen
    local ms=rawget(_G,'ProjectWZMMatchStart') local ph=ev.guest and type(ms)=='table' and ms.phase
    if ph and ph~='idle' and ph~='error' then G.log[#G.log+1]='log:lobby: an own match is starting ('..ph..'), no dialog' else
    pcall(G.lobbyDlgShow,ev) end
   else G.lobbyPend=nil end
  else G.lobbyPend=nil end
  G.lobbyDrops=type(cfg)=='table' and tonumber(cfg.lobby_drops) or G.lobbyDrops
  if role~='guest' then G.lobbySilent=nil G.lobbyViewAt=nil G.lobbyAnswers=nil end
  G.lobbyPrev=(role~='solo') and {role=role,host=host and host.name or '',x=host and G.lobbyX(host.xuid) or '',names=names} or false
  local mem
  local dw=(G.lobbyDlg and G.lobbyDlg.guest and G.lobbyDlg.why) or (G.lobbyDlgWait and G.lobbyDlgWait.guest and G.lobbyDlgWait.why) or ''
  if G.lobbyLeftMem and G.lobbyFixPriv then mem=G.lobbyLeftMem   -- kept until our own party is up: the menu's Lua often starts twice
  elseif G.lobbyDeadSig or dw~='' then mem='dead|'..((G.lobbyDeadHost or ''):gsub('[|,]',' '))..'|'..(G.lobbyDeadSig or '')..'|'..dw:gsub('|',' ') else
  mem=(role~='solo') and (role..'|'..((host and host.name or ''):gsub('[|,]',' '))..'|'..(host and G.lobbyX(host.xuid) or '')..'|'..(table.concat(list,','):gsub('|',' '))..'|'..tostring(G.lobbyDrops or 0)..'|'..(G.lobbyAnswers and '1' or '0')) or '' end
  if mem~=G.lobbyMemSent then G.lobbyMemSent=mem G.pending[#G.pending+1]='lan:lobby_mem='..mem end
  -- [gueststats] (2026-12-10) a guest's own operator, skins and loadouts in the host's match: joining switches the game to
  -- the online profile (dvar onlinegame 1 -> stats source 0), which is never loaded offline, so a guest had no player data
  -- in the match and the host's server gave it the defaults. As a guest the stats source is kept on the offline profile
  -- (native lan:lobby_guest_stats, the game's per-controller source override); back to normal when not a guest. The
  -- switch is only changed out of matches (a match keeps what it started with).
  -- Back to normal only after 30 s as a non-guest: when the host starts a Battle Royale match its lobby is rebuilt
  -- for the bots and the guest's member list briefly stops showing a host, so the role read 'solo' ~10 s before the
  -- match loaded and the switch went back to normal just in time to cost the guest its skins (A15 log 2026-12-10,
  -- "lobby: not a guest any more" at the host's start).
  -- (2026-12-11, user: "the host sometimes can't choose a loadout either") the host too: a hosted match does not always
  -- run the offline start that puts onlinegame to 0, and then the host's own match read the empty online profile as well.
  -- So while hosting a lobby (with or without guests yet) the source is kept on the offline profile too.
  if not ig then local gs=(role=='guest' or role=='host' or (G.lan and G.lan.hosting and not G.lan.joined)) and '1' or '0'
   if gs=='1' then G.gsOffAt=nil elseif G.gsSent=='1' then
    local now=os.time() G.gsOffAt=G.gsOffAt or now
    if now-G.gsOffAt<30 then gs='1' end
   end
   if gs~=G.gsSent then G.gsSent=gs G.gsOffAt=nil G.pending[#G.pending+1]='lan:lobby_guest_stats='..gs
    G.log[#G.log+1]='log:lobby: stats source '..(gs=='1' and 'kept on the offline profile ('..role..')' or 'normal') end end
  -- [omni] the movement rule must be the same on the host and its guests (the client predicts the movement): a guest takes
  -- the host's (no answer yet or an older host = the game's movement). Only out of matches, and back to our own after
  -- 30 s as a non-guest, for the same reason as above.
  -- [tpp] the third-person rule goes the same way.
  if not ig then
   local function follow(key,cmd)
    G.ownRule=G.ownRule or {} local st=G.ownRule[key] or {} G.ownRule[key]=st
    local mv='-1'
    if role=='guest' then mv=(G.lobbyView and G.lobbyView.rules[key]==1) and '1' or '0' end
    -- [moremodes] a DMZ host plays with MWII's movement (omni.inc mw_tick), so its guests do too
    if role=='guest' and key=='rebirth_rain' then local v=G.lobbyView mv=tostring(v and (v.map=='mp_mgl_escape4' and v.mood or v.map=='mp_mgl_verdansk' and v.mood==3 and 3) or 1) end   -- [rain]
    if role=='guest' and key=='rule_movement' and G.lobbyView and G.lobbyView.res==G.DMZ_MODE and not G.isMPMapG(G.lobbyView.map) then mv='2' end
    if mv~='-1' then st.offAt=nil elseif st.sent and st.sent~='-1' then
     local now=os.time() st.offAt=st.offAt or now if role=='solo' and now-st.offAt<30 then mv=st.sent end
    end
    if mv~=st.sent then st.sent=mv st.offAt=nil G.pending[#G.pending+1]='lan:'..cmd..'='..mv end
   end
   follow('rule_movement','lobby_move') follow('rule_tpp','lobby_tpp') follow('rebirth_rain','lobby_night')
  end
 end
 -- the equipped operator's torso picture: <skin portrait>_portrait -> _torso (e.g. jup_ui_operator_uniform_01_skin_torso), else the operator's own
 function G.pcTorsoName()
  local O=rawget(_G,'OPERATOR') if not O then return nil end
  local ok,ref=pcall(O.GetEquippedOperatorRef,0,G.side and G.side() or 0) if not ok or type(ref)~='string' or ref=='' then return nil end
  G.pcOpData=G.pcOpData or {}
  local op=G.pcOpData[ref]
  if not op then local ok2,all=pcall(O.GetAllOperatorsDataTable,0) for _,o in ipairs(ok2 and all or {}) do if o.ref==ref then op=o end end G.pcOpData[ref]=op end
  if not op then return nil end
  local sref pcall(function() sref=O.GetEquippedItemForLootType(0,ref,8) end)
  local ok3,sk=pcall(O.GetSkinsTableForOperator,op)
  for _,s in ipairs(ok3 and sk or {}) do
   if (s.ref==sref or tostring(s.lootIndex)==tostring(sref)) and type(s.lootImage)=='string' and s.lootImage:find('_portrait$') then return (s.lootImage:gsub('_portrait$','_torso')) end
  end
  return op.torsoImage
 end
 -- Android: the PC main menu only while a controller is connected. When it goes away, our pages close, the PC hub is
 -- removed and the mobile hub gets its widgets back (alpha as found, touch input on).
 function G.pcUnhub()
  for _,f in ipairs({'pkClose','loClose','gsClose','opClose','bkClose','laClose'}) do if G[f] then pcall(G[f]) end end
  local menu,o=G.pcFor,G.pcRoot
  G.pcRoot=nil;G.pcFor=nil;G.navFocus.hub=nil
  if o then pcall(function() o:RemoveFromParent() end) end
  local L=menu and menu.MobileMainHubLayout
  if L then
   local P=L.MobilePlayPanel
   local ws={P,L.MobileMainHubBottomLeftMenuStack,L.HeaderRight,L.HeaderLeft,L.TopoSeasonHeader,L.MatchSummaryBtn,L.SeasonGlow,L.Glow,L.MatchmakingBanner,menu.MobileEventCountdownPanel}
   for i=1,10 do local w=ws[i]   -- (not ipairs: a missing widget would end the list)
    if w and w._wzmNoIn then
     w._wzmNoIn=nil
     for _,f in ipairs({'SetHandleMouseTree','SetHandleTouchTree'}) do if w[f] then pcall(w[f],w,true) end end
     G.nfUnpin(w,'pchub',w._wzmA0)
     w._wzmA0=nil
    end
   end
   if menu.PleaseWait then G.nfUnpin(menu.PleaseWait,'pchub') end
  end
  G.log[#G.log+1]='log:pc main menu off (menu style mobile)'
 end
 -- the mobile hub's widgets under the PC hub (all of them: a missing one must not end the list, which ipairs did)
 function G.pcHubHide(menu)
  local L=menu and menu.MobileMainHubLayout
  if not L then return end
  local ws={L.MobilePlayPanel,L.MobileMainHubBottomLeftMenuStack,L.HeaderRight,L.HeaderLeft,L.TopoSeasonHeader,L.MatchSummaryBtn,L.SeasonGlow,L.Glow,L.MatchmakingBanner,menu.MobileEventCountdownPanel,menu.PleaseWait}
  for i=1,11 do if ws[i] then hideKeep(ws[i]) end end
 end
 -- START MATCH with the real start phases (2026-12-05, replaces the 5 s countdown of the same morning): pressing START
 -- MATCH (main menu, or the LAN PLAY page while hosting; click / tap, A on it, Start) runs the start at once. While it
 -- runs, the button is grey with CANCEL on it and a small line with what the game is doing and the time since the
 -- press, like the game's own matchmaking banner: PREPARING LOBBY 0:01 -> CREATING MATCH 0:02 -> LOADING MAP: MEAT 0:04.
 -- The phases come from the Lab's local-play state (defaultLua.lua, ProjectWZMMatchStart: phase, started, cancel).
 -- CANCEL (pressed again, or B on the main menu) calls its cancel() and gives the yellow START MATCH back. Once the map
 -- really loads (MP_COMMON.StartPrivateMatch called: started) it can't be stopped any more and CANCEL is dimmed. A LAN
 -- host's start (G.lanStart) can't be stopped at all (the guests are told at once): STARTING MATCH, then LOADING MAP.
 -- A start that fails, stalls (no new phase for 60 s, 120 s while the map loads) or goes back to idle on the main menu
 -- gives START MATCH back (log line). Opening another page or leaving the main menu cancels a start that can still be
 -- cancelled, so a match never starts later out of nowhere. In someone else's lobby START MATCH is grey with WAITING FOR
 -- HOST and does nothing (touch, click, A, Start); it is also taken out of the controller's list. The state lives in
 -- G.sc / G.scWait and the buttons are drawn from it every tick (a rebuilt page shows it too). Windows and Android alike.
 G.SC_GREY=7105644    -- 0x6C6C6C: the button while a start runs
 G.SC_WAIT=4737096    -- 0x484848: the button while waiting for the host
 G.scN=G.scN or 0     -- G.tick counter (5 a second on both platforms)
 -- seconds since the press: os.time (wall clock, whole seconds; it also runs on while loading the map holds the ticks
 -- back), the tick count if os.time is missing. There is no millisecond clock in this Lua (Engine.GetMilliseconds is
 -- missing, CoD.GetUTCMilliseconds is 0 offline, os.clock is CPU time on Android).
 local function scNow() local ok,t=pcall(os.time) if ok and type(t)=='number' then return t end end
 function G.scElapsed(sc)
  local t=scNow()
  if t and sc.t0 then return math.max(0,t-sc.t0) end
  return math.floor((G.scN-sc.n0)/5)
 end
 local function scClock(s) s=math.floor(s or 0) return string.format('%d:%02d',math.floor(s/60),s%60) end
 local function scMS() local ms=rawget(_G,'ProjectWZMMatchStart') if type(ms)=='table' then return ms end end
 local function scLanMap() local m=(rawget(_G,'ProjectWZMMPMaps') or {})[G.lan.map or 1] return m and m.name end
 -- in someone else's lobby? More than one player (the bots of the last match stay in the member list with 32-bit ids)
 -- and we are not the host (our LAN state, or the party's member 0 is us). -> true, the host's name
 function G.scGuest()
  -- the lobby agent's helper when it is there: 'solo' | 'host' | 'guest', humans, host name
  if G.lobbyRole then local ok,role,_,hn=pcall(G.lobbyRole) if ok and (role=='solo' or role=='host' or role=='guest') then return role=='guest',type(hn)=='table' and hn.name and string.upper(tostring(hn.name)) or (type(hn)=='string' and string.upper(hn)) or nil end end
  local host,members=G.lanState()
  if host or (members or 1)<=1 then return false end
  local players,hostName,meHost=0,nil,false
  for i=0,math.min(members,18)-1 do
   local x,idx,mine,nm
   pcall(function()
    local p='alwaysLoaded.activeParty.members.'..i..'.'
    x=tonumber(LUI.DataSourceInGlobalModel.new(p..'xuid'):GetValue(0))
    idx=tonumber(LUI.DataSourceInGlobalModel.new(p..'memberIndex'):GetValue(0))
    mine=LUI.DataSourceInGlobalModel.new(p..'isMyPlayer'):GetValue(0)
    nm=LUI.DataSourceInGlobalModel.new(p..'gamertag'):GetValue(0)
   end)
   if x and x>=4294967296 then
    players=players+1
    if idx==0 then
     if mine==true then meHost=true end
     nm=tostring(nm or ''):gsub('%(.*$','')
     if nm~='' and not nm:find('xhash',1,true) and nm:sub(1,1)~='@' then hostName=string.upper(nm) end
    end
   end
  end
  if players<=1 or meHost then return false end
  return true,hostName
 end
 -- Android: the launcher page (the Lua page G.lnRoot, or the start page of wzm_android.js) is open
 function G.scLnOpen() local c=G.cfg return type(c)=='table' and tonumber(c.launcher_page)==1 and tonumber(c.launcher_done)~=1 end
 -- the parts of a button() (its fill and its text) for scDraw
 function G.scEl(b) local f=b and b:getFirstChild() local t=f and f:getNextSibling() if f and t then return {f=f,t=t} end end
 -- one START MATCH button's look: yellow START MATCH, grey CANCEL with the phase and the time, or WAITING FOR HOST
 local function scLook(kind)
  local sc=G.sc
  if sc and sc.kind==kind then return G.SC_GREY,'CANCEL',sc.canCancel and 16777215 or 9211020,sc.label..'  '..scClock(G.scElapsed(sc)),14540253 end
  if kind=='hub' and G.scWait and G.rdyHost then return ACCENT,'READY UP',DARK,'THE HOST WAITS FOR YOU',4210752 end   -- [ready]
  if kind=='hub' and G.scWait then return G.SC_WAIT,'WAITING FOR HOST',11184810,G.scWaitHost and ('HOST: '..G.scWaitHost) or 'THE HOST STARTS THE MATCH',9211020 end
  if G.bo6Again==1 then return G.SC_WAIT,'ONE MOMENT',11184810,'LOADING BO6 GUNS...',14540253 end   -- [bo6again]
 end
 local function scDraw(el,kind,sub)
  if not el then return end
  local fill,big,bigC,line,lineC=scLook(kind)
  local sig=tostring(fill)..'|'..tostring(big)..'|'..tostring(bigC)..'|'..tostring(line)
  if el.sig==sig then return end
  el.sig=sig
  pcall(el.f.SetRGBFromInt,el.f,fill or ACCENT)
  pcall(el.t.SetRGBFromInt,el.t,bigC or DARK)
  if el.s then
   pcall(function() el.t:setText(big or el.base or 'START MATCH') end)
   pcall(function() el.s:setText(line or sub or '') end)
   pcall(el.s.SetRGBFromInt,el.s,lineC or 4210752)
  else pcall(function() el.t:setText(big and (big..'   |   '..line) or 'START MATCH') end) end
 end
 function G.scRedraw()
  if G.pcStartEl and G.pcRoot then scDraw(G.pcStartEl,'hub','OFFLINE  |  WITH BOTS') end
  if G.lanStartEl then scDraw(G.lanStartEl,'lan') end   -- (also while lanOpen builds the page, before G.lanOverlay is set)
 end
 local function scEnd(sc,what,why)
  if G.sc==sc then G.sc=nil end
  if what=='finished' and sc.fin then what='screen left' end   -- 'finished' was logged when the map began to load
  G.log[#G.log+1]='log:start '..what..' ('..sc.kind..', '..tostring(why)..', after '..scClock(G.scElapsed(sc))..')'
  G.scRedraw()
 end
 -- CANCEL: stops the Lab's start while it still can (before StartPrivateMatch). true = stopped, START MATCH is back
 function G.scCancel(why)
  local sc=G.sc if not sc then return false end
  local ms=scMS()
  if sc.canCancel and not sc.lan and ms and ms.started then sc.canCancel=false end
  if not sc.canCancel then
   if not sc.toldLate then sc.toldLate=true;G.log[#G.log+1]='log:start cancel not possible any more ('..tostring(why)..', '..sc.label..')' end
   return false
  end
  local ok,r=false,false
  if ms and ms.cancel then ok,r=pcall(ms.cancel) end
  scEnd(sc,'cancelled',tostring(why)..((ok and r) and '' or ', nothing left to stop'))
  return true
 end
 -- which input pressed it (for the log): the controller letters come through G.navEvent
 do local prev=G.navEvent
  function G.navEvent(k) G.scVia='controller '..tostring(k) local ok,err=pcall(prev,k) G.scVia=nil if not ok then error(err,0) end end
 end
 -- START MATCH pressed. kind: 'hub' (main menu) or 'lan' (LAN PLAY page); root: the page; act: the start itself
 function G.scPress(kind,root,act)
  local via=G.scVia or 'touch / click'
  if G.scLastN and G.scN-G.scLastN<3 then return end   -- one press seen twice (button_action + button_action_disable, Android touch)
  G.scLastN=G.scN
  if kind=='hub' and G.scWait then
   if not G.scWaitTold then G.scWaitTold=true;G.log[#G.log+1]='log:start pressed while waiting for the host: ignored ('..via..')' end
   return
  end
  if kind=='hub' and G.android and (G.lnRoot or G.scLnOpen() or G.scN-(G.scLnN or -99)<10) then
   G.log[#G.log+1]='log:start pressed while the launcher page is open or just closed: ignored ('..via..')' return
  end
  local sc=G.sc
  if sc then if sc.kind==kind then G.scCancel('pressed again, '..via) end return end
  if G.bo6Wait('START MATCH') then return end   -- [bo6again]
  local host=G.lanState()
  -- (2026-12-07) hosting with a Battle Royale map: startNow runs the normal (Lab) start, so follow its phases and map
  -- name like a local start (before: "LOADING MAP: HARDHAT" from the multiplayer LAN list)
  local hbr=false
  if kind=='hub' and G.lan.hosting and host then
   local hl=rawget(_G,'ProjectWZMLocalCustomization') hbr=true
   if type(hl)=='table' then for _,m in ipairs(rawget(_G,'ProjectWZMMPMaps') or {}) do if m.ref==hl.selectedMap then hbr=false end end end
  end
  local lan=kind=='lan' or ((G.lan.hosting and host and not hbr) and true or false)
  sc={kind=kind,root=root,lan=lan,t0=scNow(),n0=G.scN,tLabel=0,canCancel=not lan,label=lan and 'STARTING MATCH' or 'PREPARING LOBBY'}
  if not lan then sc.map=(G.playSummary()) end
  local ms=scMS()
  if not lan and ms and ms.phase and ms.phase~='idle' then   -- a start runs already (e.g. stuck): show that one, start nothing
   G.sc=sc;sc.ph=nil
   G.log[#G.log+1]='log:start begun ('..kind..', a start runs already: phase '..tostring(ms.phase)..', via '..via..')'
   G.scRedraw() return
  end
  G.sc=sc
  G.log[#G.log+1]='log:start begun ('..kind..', '..(lan and 'lan host' or 'local')..', via '..via..')'
  local ok,r=pcall(act)
  if G.sc~=sc then return end
  if not ok then scEnd(sc,'failed','error '..tostring(r)) return end
  if r=='guest' then scEnd(sc,'failed','in someone else\'s lobby, the host starts the match') return end
  if lan then
   sc.map=scLanMap()
   if tostring(G.lan.status or ''):find('^COULD NOT START') then scEnd(sc,'failed',G.lan.status) return end
  else
   ms=scMS()
   if not ms or ms.phase=='idle' then scEnd(sc,'failed','the game did not begin the start: selection not valid or map not installed') return end
  end
  G.scRedraw()
 end
 -- the controller list of the main menu without START MATCH while waiting for the host (and with it again after)
 function G.scNav()
  local root=G.pcRoot if not root then return end
  G.scNavRoot=root
  local l=G.navItems[root] if not l then return end
  if G.scWait and not G.rdyHost then
   for i=#l,1,-1 do if l[i].id=='WZMPcStart' then table.remove(l,i) end end
   if G.navFocus.hub==nil or G.navFocus.hub=='WZMPcStart' then G.navFocus.hub='WZMPcLan' end   -- (ONLINE, just above)
  elseif G.pcStartAct then G.navAdd(root,'WZMPcStart',-904,354,500,130,G.pcStartAct) end
 end
 -- every tick (G.tick): the guest look, then the running start's phase / time, and its end
 function G.scTick()
  if G.dmzTrio then pcall(G.dmzTrio) end
  G.scN=G.scN+1
  if G.android and (G.lnRoot or G.scLnOpen()) then G.scLnN=G.scN end
  -- in someone else's lobby? (about once a second while the PC main menu is up)
  if G.pcRoot and G.scN%5==0 then
   local ok,w,h=pcall(G.scGuest)
   if ok then
    w=(w and G.topName=='MainMenuMobile') and true or false
    if w~=(G.scWait==true) then G.log[#G.log+1]='log:start waiting for host '..(w and ('on (host '..tostring(h or '?')..')') or 'off') end
    if w~=(G.scWait==true) or h~=G.scWaitHost then G.scWait=w or nil;G.scWaitHost=w and h or nil;G.scWaitTold=nil;G.scNav() end
   end
  elseif not G.pcRoot and G.scWait then G.scWait=nil;G.scWaitHost=nil;G.log[#G.log+1]='log:start waiting for host off (main menu gone)' end
  if G.pcRoot and G.scNavRoot~=G.pcRoot then G.scNav() end
  local sc=G.sc
  if sc then
   local inMatch=false pcall(function() inMatch=CONDITIONS.InGame() and true or false end)
   if inMatch then scEnd(sc,'finished','in the match') G.scRedraw() return end
   -- the phase and whether it can still be cancelled
   local label,can=sc.label,sc.canCancel
   if sc.lan then
    label=G.scElapsed(sc)>=2 and ('LOADING MAP: '..tostring(sc.map or '?')) or 'STARTING MATCH';can=false
    -- (G.lanStart calls StartPrivateMatch 1.5 s after the press)
    if G.scElapsed(sc)>=2 and not sc.fin then sc.fin=true;G.log[#G.log+1]='log:start finished ('..sc.kind..', lan host, map loading handed to the game)' end
   else
    local ms=scMS() local ph=ms and ms.phase or 'idle'
    -- (the match itself runs in another Lua state: back on the main menu the Lab's state is idle again, or still
    -- loading with sawGame set until its next tick)
    if ms and (ms.sawGame or (ph=='idle' and sc.sawStarted)) then scEnd(sc,'finished','back from the match') return end
    if ph=='error' then pcall(ms.cancel) scEnd(sc,'failed','error '..tostring(ms.error)) return end
    if ph=='idle' then scEnd(sc,'failed','the start went back to idle on the main menu') return end
    if ms.started then sc.sawStarted=true end
    local key=ph..(ms.started and ' (map loading)' or '')
    if key~=sc.ph then sc.ph=key;G.log[#G.log+1]='log:start phase '..key end
    -- the map really loads now: the game takes over (the match runs in another Lua state, this one may not tick again)
    if ms.started and not sc.fin then sc.fin=true;G.log[#G.log+1]='log:start finished ('..sc.kind..', map loading handed to the game, after '..scClock(G.scElapsed(sc))..')' end
    -- hosting: the system-link lobby; create / start: the match lobby; loading: rules, bots and map set, the game's
    -- StartPrivateMatch 1.75 s later (until then CANCEL still works), then the map loads
    if ms.started then label='LOADING MAP: '..tostring(sc.map or '?');can=false
    elseif ph=='hosting' then label='PREPARING LOBBY'
    elseif ph=='loading' then label='LOADING MAP: '..tostring(sc.map or '?')
    else label='CREATING MATCH' end
   end
   if label~=sc.label then sc.label=label;sc.tLabel=G.scElapsed(sc) end
   sc.canCancel=can
   -- still where it began?
   local away=nil
   if sc.kind=='hub' then
    if G.topName~='MainMenuMobile' then away='main menu left ('..tostring(G.topName)..')'
    elseif not G.pcRoot then away='pc main menu gone'
    elseif G.overlay or G.lanOverlay or G.playOverlay or G.laRoot or G.opRoot or G.bkRoot or G.loRoot or G.pkRoot or G.gsRoot then away='another page opened'
    elseif G.android and G.lnRoot then away='launcher page open' end   -- Android: the launcher page (G.lnTick) over the main menu
    if not away and G.pcRoot~=sc.root then sc.root=G.pcRoot;G.log[#G.log+1]='log:start: main menu rebuilt, the start goes on' end
   elseif not G.lanOverlay or G.lanTop~=G.topName then away='lan page closed' end
   if away then
    if not (can and G.scCancel(away)) then scEnd(sc,'finished',away..(can and '' or ', the match start goes on')) end
    return
   end
   -- stalled? (no new phase for 60 s; 120 s while the map loads with the main menu still up. On a phone the game first
   -- compiles its shaders behind this menu, 150 to 300 s on an Adreno 660 after a driver change, the longer the hotter: 300 s there, as tested on the S21 FE)
   local limit=can and 60 or (G.android and 300 or 120)
   if G.scElapsed(sc)-(sc.tLabel or 0)>=limit then
    local ms=scMS()
    if can and ms and ms.cancel then pcall(ms.cancel)
    elseif ms and ms.started and ms.phase=='loading' and not ms.sawGame then ms.phase='idle';ms.started=nil end   -- no match came: START MATCH works again
    scEnd(sc,'failed','no progress for '..limit..' s in '..label) return
   end
  end
  G.scRedraw()
 end
 function G.pcHub(top)
  local menu=top and top.menu; local L=menu and menu.MobileMainHubLayout
  if not L then return end
  local P=L.MobilePlayPanel
  G.pcHubHide(menu)
  if G.pcFor==menu and G.pcRoot and G.pcHubSec~=G.hubKey() and not (G.overlay or G.lanOverlay or G.playOverlay or G.laRoot or G.opRoot or G.bkRoot or G.loRoot or G.lnRoot or G.lobbyDlg) then   -- DMZ has its own play list (no BOTS, no RULES)
   local r=G.pcRoot G.pcRoot=nil G.pcFor=nil G.navItems[r]=nil G.navFocus.hub=nil pcall(function() r:RemoveFromParent() end)
  end
  if G.pcFor==menu and G.pcRoot then
   -- the background picture (ui/menu_bg.rgba in the game texture loading_mp_generic_bg) or the 3D scene
   if G.pcBg then local a=(type(G.cfg)=='table' and tonumber(G.cfg.menu_bg)==1 and tonumber(G.cfg.menu_bg_scene)==0) and 1 or 0 if G.pcBgA~=a then G.pcBgA=a;pcall(G.pcBg.SetAlpha,G.pcBg,a);if G.pcTorso then pcall(G.pcTorso.SetAlpha,G.pcTorso,a) end end end
   -- the equipped operator in front of the picture (its skin's torso cut-out), checked about once a second
   G.pcTorsoT=(G.pcTorsoT or 0)+1
   if G.pcTorso and G.pcBgA==1 and G.pcTorsoT%5==0 then local m=G.pcTorsoName() if m and m~=G.pcTorsoM then G.pcTorsoM=m;pcall(function() G.pcTorso:setImage(RegisterMaterial(m)) end) end end
   local s1,s2,s3=G.playSummary()
   for k,v in pairs({map=s1,mode=s2,bots=s3,rules=G.rulesSummary()}) do local t=G.playText[k] if t and G['pcLast_'..k]~=v then G['pcLast_'..k]=v;t:setText(v) end end
   local lab=(G.lobbyLab and G.lobbyLab()) or labSel() local ref=lab and lab.selectedMap   -- [lobby] a guest: the host's map
   if ref and ref~=G.pcMapRef and G.pcMapImgHolder then
    G.pcMapRef=ref
    local c=G.pcMapImgHolder:getFirstChild() while c do local nx=c:getNextSibling() pcall(function()c:RemoveFromParent()end) c=nx end
    mapImage(G.pcMapImgHolder,ref,G.pcMapBox[1],G.pcMapBox[2],G.pcMapBox[3],G.pcMapBox[4])
   end
   if G.pcCash then local v=G.dbMoney(G.dbK()[1]) if v~=G.pcCashV then G.pcCashV=v pcall(function() G.pcCash:setText(v) end) end end
   pcall(G.pcLobbyUpdate)
   if G.lobbyHubRefresh then pcall(G.lobbyHubRefresh) end   -- [lobby]
   do
      local b=type(G.cfg)=='table' and tonumber(G.cfg.boot_id)
      if b and not G.secAsked and tonumber(G.cfg.lab_section_boot)~=b and not (G.overlay or G.lanOverlay or G.playOverlay or G.opRoot or G.bkRoot or G.laRoot or G.loRoot or G.lnRoot or G.lobbyDlg)
         and not (G.lobbyLab and G.lobbyLab()) then G.secAsked=true;G.playOpen(menu,'section') end end
   if G.pcSideShown~=G.side() or G.pcSidePad~=(type(G.cfg)=='table' and G.cfg.pad_connected) or G.pcSideSec~=(G.section and G.section()) then pcall(G.pcSideUpdate) end   -- [side]
   return
  end
  G.pcFor=menu
  local trigger=P and P.MobileGameModeSelected
  local play=P and P.MobilePlayButton
  local nav=findId(L.MobileMainHubBottomLeftMenuStack,'tabNavigator')
  local gear=nav and findId(nav,'tab3',3)
  G.pcGear=gear   -- [gunmod] MODIFY in the DMZ stash opens it
  local settings=findId(L.HeaderRight,'SettingsButton')
  local o=LUI.UIElement.new();o.id='WZMPcHub';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
  -- full-screen background picture (hidden while [ui] menu_bg=0); the OPERATORS page hides it with the hub
  do local e=LUI.UIImage.new();e:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
     pcall(function() e:setImage(RegisterMaterial('loading_mp_generic_bg')) end)
     G.pcBgA=(type(G.cfg)=='table' and tonumber(G.cfg.menu_bg)==1 and tonumber(G.cfg.menu_bg_scene)==0) and 1 or 0;e:SetAlpha(G.pcBgA);o:addElement(e);G.pcBg=e
     -- the 3D operator is behind the picture: the equipped skin's torso cut-out stands in front of it instead
     local t=LUI.UIImage.new();t:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,-380*_1080p,420*_1080p,-450*_1080p,540*_1080p)
     G.pcTorsoM=G.pcTorsoName();if G.pcTorsoM then pcall(function() t:setImage(RegisterMaterial(G.pcTorsoM)) end) end
     t:SetAlpha(G.pcBgA);o:addElement(t);G.pcTorso=t end
  -- [ui2] top bar: the side (a click: the start screen again), the pages, settings on the right
  G.pcHubSec=G.hubKey() G.pcHubO=o G.navItems[o]={}
  local C,ut=G.UC,G.ut local key=G.pcHubSec
  local tabs={{'PLAY',nil},{'LOADOUTS',function() G.loWant=true;press(gear) end},{'OPERATORS',function() G.opOpen(menu) end},{'BARRACKS',function()G.bkOpen(menu)end}} if key=='dmz' then tabs=G.dmzTabs(1) end
  G.ubar(o,key=='dmz' and 'DMZ' or key=='mp' and 'MULTIPLAYER' or 'WARZONE',nil,tabs,1)
  hit(o,'WZMPcSection',-930,-536,key=='dmz' and 180 or 310,78,function()G.playOpen(menu,'section')end)
  G.pcTabActs={false} for i=2,#tabs do G.pcTabActs[i]=tabs[i][2] end   -- LB / RB switch these (G.pcSwitch)
  ut(o,'SETTINGS',764,-512,140,30,23,'r',C.gr) hit(o,'WZMPcSettings',776,-536,140,78,function()press(settings)end)
  ut(o,G.android and 'GRAPHICS' or 'PC SETTINGS',574,-512,180,30,23,'r',C.gr) hit(o,'WZMPcGraphics',586,-536,180,78,function()G.open(menu)end)
  G.pcCash=key=='dmz' and ut(o,'',344,-515,210,36,28,'r',C.wh) or nil G.pcCashV=nil
  -- the play card (left, from the bottom up): PLAY, then RULES / BOTS / MODE (not in DMZ: the island is always full), the map and its picture
  local m1,m2,m3=G.playSummary() G.playText={}
  for _,k in ipairs({'map','mode','bots','rules'}) do G['pcLast_'..k]=nil end
  local function row(k,label,value,id,y,kind)
   rect(o,-904,y,500,86,C.card,0.96) ut(o,label,-880,y+12,200,24,18,'l',C.gr) G.playText[k]=ut(o,value,-880,y+40,360,32,#tostring(value)>30 and 20 or 26,'l',C.wh)
   ut(o,'CHANGE',-520,y+30,92,26,20,'r',C.gr) hit(o,id,-904,y,500,86,function()G.playOpen(menu,kind)end) end
  local dz=key=='dmz' local py,ph
  if dz then py,ph=-44,270
   rect(o,-904,226,500,116,C.card,0.96) G.playText.map=ut(o,m1,-880,244,380,46,38,'l',C.wh) G.playText.mode=ut(o,m2,-880,294,380,28,21,'l',C.gr) ut(o,'CHANGE',-520,272,92,26,20,'r',C.gr)
   hit(o,'WZMPcMap',-904,py,500,386,function()G.playOpen(menu,'map')end)
  else py,ph=-266,230
   rect(o,-904,-36,500,86,C.card,0.96) G.playText.map=ut(o,m1,-880,-14,380,44,34,'l',C.wh) ut(o,'CHANGE',-520,-6,92,26,20,'r',C.gr)
   hit(o,'WZMPcMap',-904,py,500,316,function()G.playOpen(menu,'map')end)
   row('mode','MODE',m2,'WZMPcModeSel',62,'mode') row('bots','BOTS',m3,'WZMPcBots',160,'bots') row('rules','RULES',G.rulesSummary(),'WZMPcRules',258,'rules')
  end
  G.pcMapBox={-904,py,500,ph} rect(o,-904,py,500,ph,C.card,0.96)
  G.pcMapImgHolder=LUI.UIElement.new();G.pcMapImgHolder:SetAnchorsAndPosition(0,0,0,0,0,0,0,0);o:addElement(G.pcMapImgHolder) G.pcMapRef=nil
  G.pcPlayHdr=ut(o,'',-904,py-38,700,28,22,'l',C.ye) G.pcPlayHdrV=nil   -- [lobby] 'SET BY THE HOST' for guests
  -- start: a local match, or the LAN match while hosting; a player in someone else's lobby waits for the host
  -- (2026-12-05) pressing it runs startNow at once and shows the start's phase and time (G.scPress, CANCEL); in someone
  -- else's lobby it is grey with WAITING FOR HOST and does nothing (G.scWait)
  G.pcStartEl={f=rect(o,-904,354,500,130,C.ye,1),t=ut(o,'PLAY',-904,376,500,56,50,'c',DARK),s=ut(o,'OFFLINE  |  WITH BOTS',-904,440,500,26,19,'c',4210752),base='PLAY'}
  local function startNow()
   local host,members=G.lanState()
   -- (2026-12-07) hosting with a Battle Royale map (Rebirth / Verdansk) selected: the LAN start below only knows the
   -- multiplayer maps, so it kept the last MP map index and loaded e.g. Hardhat TDM while the guests were told Rebirth
   -- (Z Flip 7 log: "lan: start mp_mgl_hardhat war" after "host settings ... mp_mgl_escape4", then the game died while
   -- loading). The Lab's own start handles BR and starts on the existing lobby when guests are in it (lan-lobby-start).
   local hlab=rawget(_G,'ProjectWZMLocalCustomization')
   local hmp=false
   if type(hlab)=='table' then for _,m in ipairs(rawget(_G,'ProjectWZMMPMaps') or {}) do if m.ref==hlab.selectedMap then hmp=true end end end
   if G.lan.hosting and host and not hmp then
    G.log[#G.log+1]='log:online: host start with '..tostring(type(hlab)=='table' and hlab.selectedMap)..' (battle royale): the normal match start, on the hosted lobby'
    press(play)
   elseif G.lan.hosting and host and G.lan.kept and G.lobbyNow and G.lobbyNow.role=='host' then
    -- [lobbykeep] the lobby kept from the last match, with guests: the Lab's start on that lobby (lan-lobby-start), as
    -- before (G.lanStart's StartPrivateMatch did not load the map on a lobby that has had a match: LOADING MAP forever)
    G.log[#G.log+1]='log:online: host start on the lobby kept from the last match (with guests)'
    press(play)
   elseif G.lan.hosting and host then
    -- [lobbykeep] alone in the lobby kept from the last match: host it again first (what HOST does), then the LAN start
    if G.lan.kept then G.lan.kept=nil G.log[#G.log+1]='log:online: host start alone on the lobby kept from the last match: hosting it again first' pcall(G.lanHost) end
    local lab=rawget(_G,'ProjectWZMLocalCustomization')
    G.lanFrom(lab,rawget(_G,'ProjectWZMMPMaps'),rawget(_G,'ProjectWZMMPModes'))
    if type(lab)=='table' then
     local a,o=tonumber(lab.botsAllies),tonumber(lab.botsOpponents)
     if a and o then G.lan.allies=a;G.lan.opp=o;G.lan.bots=a+o   -- per team (0 + 0 = no bots)
     else G.lan.allies=nil;G.lan.opp=nil;G.lan.bots=type(lab.botsMP)=='number' and lab.botsMP or 11 end   -- [lanbots] 11 as the menu shows it: 0 here gave a match without bots to who never opened the BOTS page
    end
    G.lanStart()
   elseif G.scGuest() then
    G.log[#G.log+1]='log:online: start pressed in a joined lobby (hosting '..tostring(G.lan.hosting)..', joined '..tostring(G.lan.joined)..', members '..tostring(members)..'), the host starts the match'
    return 'guest'
   else press(play) end
  end
  G.pcStartReal=function() G.scPress('hub',o,startNow) end
  G.pcStartAct=function()   -- [ready] DMZ: the loadout and READY first
   if G.bo6Again==1 and not G.sc and not G.scWait then G.bo6Wait('START MATCH') return end   -- [bo6again] not the DMZ page either
   local ms=scMS()
   if G.rdyHost or (G.isDMZ() and not G.sc and not G.scWait and not (ms and ms.phase and ms.phase~='idle')) then G.rdyAway=nil if not G.playOverlay then G.readyOpen('start pressed') else G.log[#G.log+1]='log:start pressed while the page '..tostring(G.playKind)..' is open: ignored' end
   else G.pcStartReal() end
  end
  hit(o,'WZMPcStart',-904,354,500,130,G.pcStartAct)
  -- right: the lobby (G.pcLobbyUpdate), below it GEAR UP (emblems, calling cards, finishing moves, vehicles) and ONLINE
  G.ubtn(o,'WZMPcGear','GEAR UP',544,340,360,66,false,function()press(gear)end)
  G.ubtn(o,'WZMPcLan','ONLINE',544,418,360,66,false,function()G.la.mode='ask';G.la.status=nil;G.laOpen(menu)end)
  G.pcSideShown=nil
  G.pcLobbyHolder=LUI.UIElement.new();G.pcLobbyHolder:SetAnchorsAndPosition(0,0,0,0,0,0,0,0);o:addElement(G.pcLobbyHolder);G.pcLobbySig=nil
  pcall(G.pcLobbyUpdate,true)
  G.pcRoot=o;G.pcEver=true;menu:addElement(o)
  G.log[#G.log+1]='log:pc main menu built (gear '..tostring(gear~=nil)..', settings '..tostring(settings~=nil)..', play '..tostring(play~=nil)..', mode '..tostring(trigger~=nil)..')'
 end
 -- LAN party guards (joining a lobby rebuilds the main menu):
 -- 1. the main menu's boot fences (sign-in, online services, ...) stay off: the Lab removes FenceGroups.MainMenuMobile at
 --    start, but the join brought it back and its online-services fence waited for ever ("Signing into online platform").
 -- 2. after the join the party UI root (MAIN_MENU) stays marked dirty because the automatic navigation fails part way,
 --    so the whole menu was rebuilt every frame (flicker, ~8 fps). Clear it once it has stayed dirty with the main menu
 --    already up.
 function G.lanGuards()
  -- only once our main menu has been up (the boot runs these fences to build the main menu in the first place)
  if not G.pcEver then return end
  local fg=rawget(_G,'FenceGroups')
  if type(fg)=='table' then
   if rawget(fg,'MainMenuMobile')~=nil then rawset(fg,'MainMenuMobile',nil);G.log[#G.log+1]='log:lan: main menu boot fences removed again' end
   if not getmetatable(fg) then setmetatable(fg,{__newindex=function(t,k,v) if k=='MainMenuMobile' then return end rawset(t,k,v) end}) end
  end
  local fm=LUI.FlowManager.GetFlowManager(LUI.primaryRoot)
  if fm and fm.isPartyUIRootDirty and not fm.isGameModeUIRootDirty and rawget(_G,'PartyUIRoot') then
   local root;pcall(function() root=LUI.DataSourceInGlobalModel.new('frontEnd.lobby.partyUIRoot'):GetValue(0) end)
   local onMain=false
   for _,mi in ipairs(fm.menuInfoStack or {}) do if mi.name=='MainMenuMobile' then onMain=true end end
   if root==PartyUIRoot.MAIN_MENU and onMain then
    G.dirtyTicks=(G.dirtyTicks or 0)+1
    if G.dirtyTicks>=3 then fm.isPartyUIRootDirty=false;G.dirtyTicks=0;G.log[#G.log+1]='log:lan: stuck party menu navigation cleared' end
   else G.dirtyTicks=0 end
  else G.dirtyTicks=0 end
 end
 -- In-match HUD ([game] hud_style, default console): the build still has the game's console HUD (LUI.MPHUD / BRHUD:
 -- minimap, compass, weapon + ammo, perks, health bar ...; its widgets load on demand). LUI.HudManager.CreateHud picks the
 -- touch HUD (MobileVirtualGamepad) while CONDITIONS.IsTouchEnabled() is true, so CreateHud is wrapped to see "no touch"
 -- only while it builds the HUD (menus keep touch / mouse input), and the HUD of a match is rebuilt once.
 -- Battle Royale with [game] hud_style=console: the game has no console BR HUD (LUI.BRHUD), so the mobile BR HUD is laid
 -- out like the console one instead: minimap top left (zone timer under it), match status (squads / players / kills)
 -- next to it, the squad list under the minimap, the kill feed lower left, own health / plates bottom left; compass,
 -- weapon / ammo / equipment stay where they are. The microphone and pause touch buttons are hidden (Esc / Start pause).
 -- Positions are in 1080p units from the top left; re-applied whenever the game moves a widget back.
 -- {widget, left, top (of the shrunk widget; nil = stays where it is), scale}
 G.BR_LAYOUT={{'BRMinimapWrapper',18,14,0.75},{'BRMatchStatusInfoWrapper',330,18,0.8},{'MissionTrackerWrapper',330,58,0.8},
  {'TeamHealthBarContainerWrapper',14,330,0.8},{'ObituaryWrapper',14,610,0.8},{'ArmorHealthWrapper',18,1046,0.7},
  {'CompassWrapper',nil,nil,0.8},{'EquipmentAreaWrapper',nil,nil,0.85},{'AmmoCounterWrapper',nil,nil,0.85}}
 G.BR_HIDE={'MicrophoneButtonWrapper','PauseButtonWrapper'}
 function G.brHudLayout(root)
  local fs=root and root.static and root.static.fullscreen
  if not fs then local function f(e,id,d) if d>3 then return end if tostring(e.id)==id then return e end local c=e:getFirstChild() while c do local r=f(c,id,d+1) if r then return r end c=c:getNextSibling() end end fs=root and f(root,'fullscreen',0) end
  if not fs then return false end
  local kids={} local c=fs:getFirstChild() while c do kids[tostring(c.id)]=kids[tostring(c.id)] or c c=c:getNextSibling() end
  if not kids.BRMinimapWrapper then return false end   -- not the BR HUD
  local ok,_,_,RW,RH=pcall(function() return LUI.primaryRoot:getRect() end)
  if not ok or not RH or RH<=0 then return false end
  -- [hudshrink] (2026-12-23) getRect counts in pixels of the rendered picture, SetAnchorsAndPosition in 1080p units * _1080p. RH/1080 is
  -- only nearly the factor between them: the picture's height is rounded up (Retroid, 70 %: 512 lines instead of 504), so every pass
  -- made the widgets 1.6 % smaller, never found them in place, and the minimap was gone after a minute. An empty element of
  -- 1000 units, measured on each pass, gives the real factor.
  local pb=kids.WZMHudProbe
  if not pb then pb=LUI.UIElement.new() pb.id='WZMHudProbe' pb:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,-500*_1080p,500*_1080p,-5*_1080p,5*_1080p) fs:addElement(pb) end
  local pk,px1,_,px2=pcall(function() return pb:getRect() end)
  local k=pk and type(px1)=='number' and type(px2)=='number' and (px2-px1)/1000 or 0
  if math.abs(k/(RH/1080)-1)>0.1 then   -- not laid out yet: the next pass; never: as before, but the sizes are kept (e._wzmBox)
   fs._wzmPbN=(fs._wzmPbN or 0)+1 if fs._wzmPbN<25 then return true end k=RH/1080 end
  local vw,vh=RW/k,RH/k
  for _,p in ipairs(G.BR_LAYOUT) do local e=kids[p[1]]
   if e then
    local sc=p[4] or 1
    if e._wzmScale~=sc and e.SetScale then pcall(e.SetScale,e,sc-1);e._wzmScale=sc end   -- SetScale(d): 1+d, around the centre
    if p[2] then
     local ok2,x1,y1,x2,y2=pcall(function() return e:getRect() end)   -- getRect is the unscaled box
     if ok2 and x1 then
      local w,h=(x2-x1)/k,(y2-y1)/k
      -- [hudshrink] about the same size as last time is that size: no rounding adds up
      local b=e._wzmBox if b and math.abs(w-b[1])<b[1]*0.1 and math.abs(h-b[2])<b[2]*0.1 then w,h=b[1],b[2] elseif w>0 and h>0 then e._wzmBox={w,h} end
      local wl,wt=p[2]+w*sc/2-w/2,p[3]+h*sc/2-h/2   -- box position that puts the shrunk widget's corner at (left, top)
      if math.abs(x1/k-wl)>2 or math.abs(y1/k-wt)>2 then
       local l,t=wl-vw/2,wt-vh/2
       pcall(function() e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,l*_1080p,(l+w)*_1080p,t*_1080p,(t+h)*_1080p) end)
      end
     end
    end
   end
  end
  local touch=G.android and not G.gnPad()   -- a phone without a controller: the pause button is its only way to the menu
  for _,id in ipairs(G.BR_HIDE) do local e=kids[id] if e then if touch and id=='PauseButtonWrapper' then G.nfUnpin(e,'brhud') else G.nfHide(e,'brhud') end end end
  return true
 end
 -- [bitparty] the kill display of Bit Party (InvasionScoreFeed: voxel kill label, points label, meter) has no texts and no
 -- pictures in 3.10: it shows raw "#x4..." codes and white boxes. Hidden as soon as its label holds such a code; Invasion
 -- uses the same display with real texts and keeps it. Kills, score and medals are shown by the normal HUD anyway.
 function G.voxTick()
  local inGame=false;pcall(function() inGame=CONDITIONS.InGame() and true or false end)
  if not inGame then G.voxW,G.voxHud,G.voxOff=nil,nil,nil return end
  local hud;pcall(function() local hm=LUI.HudManager.GetInstance() hud=hm and (hm.activeHud or hm.activeHUD) end)
  if not hud then G.voxHud,G.voxW,G.voxOff=nil,nil,nil return end   -- [hudfree] squad out: no HUD, and none kept
  if G.voxHud~=hud then G.voxHud,G.voxW,G.voxOff=hud,nil,nil end
  if G.voxOff then G.voxOff:SetAlpha(0) return end   -- on every tick: the game switches it on again once after the start
  if not G.voxW then
   local function kid(e,id) local c=e:getFirstChild() while c do if tostring(c.id)==id then return c end c=c:getNextSibling() end end
   local w=hud for _,id in ipairs({'static','fullscreen','InvasionScoreFeedWrapper'}) do w=w and kid(w,id) end
   local f=w and kid(w,'InvasionScoreFeed') local l=f and kid(f,'VoxelModeKillLabel')
   if not l then return end
   G.voxW={w,l}
  end
  local t=G.voxW[2]:getText()
  if type(t)=='string' and t:find('^#[xX]%x+$') then G.voxOff=G.voxW[1];G.voxOff:SetAlpha(0);G.log[#G.log+1]='log:bit party kill display without texts hidden' end
 end
 -- [moremodes] DMZ exfil zones: inside one, the seconds until DMZ extracts (10), top middle under the compass.
 -- The runtime sends cfg.exfil = {d units, h heading, t seconds inside}
 -- only in a match whose exfil script it patched (lab_offline.c dmz_exfil_track).
 function G.stashTick()
  pcall(G.dbTick)   -- [dbase]
  do local ok,err=pcall(G.readyTick) if not ok and G.rdyErr~=tostring(err) then G.rdyErr=tostring(err) G.log[#G.log+1]='log:ready error '..tostring(err) end end
  if G.playOverlay and G.playKind=='stash' and G.playParent and G.stashSig()~=G.stashPageSig then pcall(G.playOpen,G.playParent,'stash') end
 end
 function G.exfilTick(cfg)
  local x=type(cfg)=='table' and type(cfg.exfil)=='table' and cfg.exfil
  local inGame=false;if x then pcall(function() inGame=CONDITIONS.InGame() and true or false end) end
  local hud;if inGame then pcall(function() local hm=LUI.HudManager.GetInstance() hud=hm and (hm.activeHud or hm.activeHUD) end) end
  if G.exfilE and G.exfilHud~=hud then pcall(function() G.exfilE:RemoveFromParent() end) pcall(function() G.gearE:RemoveFromParent() end) G.exfilE,G.exfilS,G.gearE,G.gearS=nil,nil,nil,nil end
  G.exfilHud=hud
  if not hud then G.bagClose() return end
  -- (Luka 2026-12-18: "grunts should just be on the map and not be like player squads") the squads / players / kills
  -- count and the kill feed count the grunt squads like players: MWII DMZ has neither, so both stay hidden in DMZ
  if G.dmzStatusHud~=hud then G.dmzStatusHud=hud;G.dmzStatus=nil;G.dmzStatusN=0 end
  if not G.dmzStatus and G.dmzStatusN<120 then
   G.dmzStatusN=G.dmzStatusN+1
   local function f(e,id,d) if d>4 then return end if tostring(e.id)==id then return e end local c=e:getFirstChild() while c do local r=f(c,id,d+1) if r then return r end c=c:getNextSibling() end end
   local a,b=f(hud,'BRMatchStatusInfoWrapper',0),f(hud,'ObituaryWrapper',0)
   if a or b then G.dmzStatus={a,b};G.log[#G.log+1]='log:dmz: squad count '..(a and 'hidden' or 'not found')..', kill feed '..(b and 'hidden' or 'not found') end
  end
  -- (2026-12-23) after a pop-up in the match the count was back for good, without a new HUD: most likely new widgets in the same
  -- HUD. So every tick hides what has the name now.
  pcall(function() local c=hud.static.fullscreen:getFirstChild() while c do local id=tostring(c.id)
   if (id=='BRMatchStatusInfoWrapper' or id=='ObituaryWrapper') and c:GetAlpha()~=0 then c:SetAlpha(0) end c=c:getNextSibling() end end)
  if G.dmzStatus then for i=1,2 do local e=G.dmzStatus[i] if e then pcall(function() if e:GetAlpha()~=0 then e:SetAlpha(0) end end) end end end
  if not G.exfilE then
   local e=LUI.UIText.new();e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,-400*_1080p,400*_1080p,-452*_1080p,-418*_1080p)
   e:SetFont(font());e:SetFontSize(30*_1080p);e:SetAlignment(LUI.Alignment.Center);e:SetRGBFromInt(15000660);hud:addElement(e)
   G.exfilE=e;G.exfilPlates=nil;G.exfilVest=nil;G.vestLvl=nil;G.gearMax=nil;G.bagSent=nil   -- a new HUD (match): the plates and the backpack are sent again
   -- the gear line under it (the mobile game has no backpack screen): the vest's plates, the guns, the insured one
   local g=LUI.UIText.new();g:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,-600*_1080p,600*_1080p,-414*_1080p,-390*_1080p)
   g:SetFont(font());g:SetFontSize(24*_1080p);g:SetAlignment(LUI.Alignment.Center);g:SetRGBFromInt(16777215);hud:addElement(g)
   G.gearE=g
  end
  -- the host's guns by name for the stash list in the lobby (the runtime saves them with the guns): "dmzn:" when changed
  local names={}
  pcall(function() local W=DataSources.inGame.player.weapons for i=1,3 do local w=W[i] or W[tostring(i)] if not w then break end
   local base=w.baseWeapon:GetValue(0) if type(base)=='string' and base~='' then
    local ref=base:gsub('_mp$','')   -- the Gunsmith's refs have no _mp ending; with it the name is one control character
    local ok,v=pcall(WEAPON.GetName,ref) if ok then local ok2,l=pcall(LocalizeString,v) v=(ok2 and type(l)=='string' and l~='') and l or v end
    v=tostring(v or ''):gsub('%c','') if v=='' or v:find('xhash',1,true) or v:sub(1,1)=='@' then v=ref end
    if not ref:find('gunless',1,true) and not ref:find('me_fists',1,true) then names[#names+1]=string.upper(v) end
    for _,q in ipairs(G.dmzInsured()) do if ref==q[1] then G.insHud=G.insHud or {} G.insHud[string.upper(v)]=true end end end end end)   -- an insured gun under its base name (a blueprint's own name is on the STASH page only)
     -- gunless / fists: the empty hands
  local nl=table.concat(names,', ')
  G.bagGuns=names
  local now=0 pcall(function() now=os.time() end)   -- wall clock (os.clock is CPU time on Android)
  if nl~='' and (nl~=G.exfilNames or now-(G.exfilNamesT or 0)>3) then   -- again every 3 s
   if nl~=G.exfilNames then G.log[#G.log+1]='log:dmz guns: '..nl end
   G.exfilNames=nl;G.exfilNamesT=now;G.pending[#G.pending+1]='dmzn:'..nl end
  -- the plates the host has in: armorHealthRatio counts against 3 plates (a full 1-plate vest is 1/3); "dmzv:" when it
  -- changes, the runtime keeps the most of a raid for the vest it saves (a looted 3-plate vest, filled)
  pcall(function() local r=tonumber(DataSources.inGame.player.armorHealthRatio:GetValue(0)) if r then
   local p=math.max(0,math.min(3,math.ceil(r*3-0.05))) 
   local l=1 pcall(function() l=tonumber(PLAYER_DATA.IO(0,0).dmzPlateCarrierLevel:get()) or 1 end) G.vestLvl=l>1 and l or 0   -- a vest put on in the raid, empty or not (1 = none)
   local sv=math.max(p,math.min(3,G.vestLvl)) G.exfilPlates=p if sv~=G.exfilVest then G.exfilVest=sv;G.pending[#G.pending+1]='dmzv:'..sv end end end)
  pcall(function()   -- [dbase] "dmzc:" the cash in the pocket, on every change: it goes to the bank when you extract
   local c=G.bagCash() if c and c~=G.bagCashSent then G.bagCashSent=c G.pending[#G.pending+1]='dmzc:'..c end end)
  pcall(function()   -- "dmzb:" what the backpack holds, on every change (the runtime saves it when you extract)
   local t,n=G.bagStored() local m='@'..G.bagSize(G.bagType())..';' for i=0,11 do local s=t[i] if s and s.it then m=m..s.it.ref..'*'..s.q..'*'..tostring(s.it.icon or '')..'*'..tostring(s.it.n)..';' end end
   if m~=G.bagSent then G.bagSent=m G.pending[#G.pending+1]='dmzb:'..m end end)
  if G.gearE then
   -- the vest of this raid: the one brought in (none = 0, cfg.dmz_stash.vest), or a better one looted
   local p=G.exfilPlates or 0 local v0=0 pcall(function() v0=tonumber(G.cfg.dmz_stash.vest) or 0 end) G.gearMax=math.max(G.gearMax or 0,v0,p,G.vestLvl or 0)
   local gs=''   -- (Luka 2026-12-18) no gear line any more: the backpack shows it
   -- a dead drop close by (lab_offline.c dmz_dead_drop): stand in it 5 s and the other guns go to the stash
   local dd,ddt,ddn=tonumber(x.dd) or -1,tonumber(x.ddt) or -1,tonumber(x.ddn) or -1
   if dd>=0 and dd<600 then
    if ddt>=5 then gs=ddn>0 and ('DEAD DROP  |  '..ddn..(ddn==1 and ' GUN' or ' GUNS')..' SENT TO THE STASH') or 'DEAD DROP  |  ONLY YOUR FIRST GUN: NOTHING TO SEND'
    elseif ddt>=0 then gs='DEAD DROP  |  SENDING YOUR OTHER GUNS IN '..(5-ddt)
    else gs='DEAD DROP '..math.floor(dd/39.37+0.5)..' M  |  STAND IN IT TO SEND YOUR OTHER GUNS TO THE STASH' end
   end
   if gs~=G.gearS then G.gearE:setText(gs);G.gearS=gs end
  end
  do local ok,err=pcall(G.bagTick,hud,x) if not ok and G.bagErr~=tostring(err) then G.bagErr=tostring(err);G.log[#G.log+1]='log:dmz backpack error '..tostring(err) end end
  local t=tonumber(x.t) or -1
  local s=t>=0 and ('EXTRACTING  '..math.max(0,10-t)) or ''   -- the zones are on the minimap (main.c dmz_marks_apply), only the countdown stays
  if s~=G.exfilS then G.exfilE:setText(s);G.exfilS=s end
 end
 -- [moremodes] the backpack in a DMZ raid (Luka 2026-12-18: "replace the in game backpack completely with a custom one that
 -- resembles the MWII one"). The game's own inventory (D-PAD DOWN / B / the backpack button: LUIRoot > MobileInventoryLayer >
 -- MobileInventoryWidget, which exists only while it is open) stays the data and the input trap: it is made invisible and
 -- moved off the screen, and this page is drawn in its layer after MWII DMZ's inventory: ON SOLDIER (armor carrier, gas mask,
 -- killstreak, self-revive), BACKPACK (5, 7 or 9 stored items, a stowed gun, plates, cash) and LOADOUT (two guns, tactical, lethal,
 -- field upgrade). Dropping is the game's own: layer:TryDropSlot(i) (some) and layer:TryDropAllSlot(i), i = 1 / 2 guns,
 -- 8 plates, 9 cash, 10 gas mask. Ammo has no tiles (Luka: "remove the ammo row and make it so when double tapping a
 -- weapon, to drop its ammo"): G.bagAmmo. The stored items are MWII's own backpack (runtime/main.c dmz_backpack), read from
 -- PLAYER_DATA dmzBackpack[0..11], used and dropped with the script's commands. An open chest (omnvars loot_container_*)
 -- takes the place of ON SOLDIER: its items are taken one by one or all at once. Tiles: 1 / 2 guns, 8 plates, 9 cash,
 -- 20..28 stored items, 40..50 the chest's items, 51 the chest's gun.
 do   -- (a block: the file's main chunk is at Lua's limit of 200 locals)
 local BAGCLASS={weapon_assault='ASSAULT RIFLE',weapon_smg='SMG',weapon_lmg='LMG',weapon_sniper='SNIPER RIFLE',weapon_dmr='MARKSMAN RIFLE',weapon_shotgun='SHOTGUN',weapon_pistol='HANDGUN',weapon_projectile='LAUNCHER',weapon_rail='LAUNCHER',weapon_melee='MELEE',weapon_melee2='MELEE',weapon_tactical='MARKSMAN RIFLE',weapon_battle='BATTLE RIFLE'}
 local BAGNAME={[3]='SHOTGUN AMMO',[4]='AR / LMG AMMO',[5]='SMG / PISTOL AMMO',[6]='SNIPER AMMO',[7]='ROCKETS',[8]='ARMOR PLATES',[9]='CASH',[10]='GAS MASK'}
 local function bagKid(e,id) local c=e and e:getFirstChild() while c do if tostring(c.id)==id then return c end c=c:getNextSibling() end end
 local function bagVal(f) local ok,r=pcall(function() return f():GetValue(0) end) if ok then return r end end
 -- the layer and its open widget
 function G.bagCash()   -- dollars in the pocket; the game counts cash in tens (the inventory's own cash tile is only filled while it is open)
  local ok,v=pcall(function() return DataSources.inGame.player.plunderAmount:GetValue(0) end) return math.floor((ok and tonumber(v) or 0)*10)
 end
 function G.bagLayer() local l=bagKid(LUI.primaryRoot,'MobileInventoryLayer') return l,l and bagKid(l,'MobileInventoryWidget') end
 -- the game's command to its scripts (the hashed Engine function the inventory uses itself)
 function G.bagCmd(c,v)
  if not G.bagFn then for k,f in pairs(Engine) do if tostring(k):find('76055c55456f05df',1,true) then G.bagFn=f end end end
  local ok,err=pcall(G.bagFn,c,v) G.log[#G.log+1]='log:dmz backpack '..c..' '..tostring(v)..(ok and '' or ' failed: '..tostring(err))
 end
 local function bagOv(n) G.bagOvs=G.bagOvs or {} local ok,v=pcall(function() local s=G.bagOvs[n] if not s then s=LUI.DataSourceFromOmnvar.new(n) G.bagOvs[n]=s end return s:GetValue(0) end) return ok and tonumber(v) or 0 end
 G.omv=bagOv
 local RARCOL={[0]=11184810,[1]=5025616,[2]=3381759,[3]=11158783,[4]=16750592}
 local KIND={plate_carrier='VEST',valuable='VALUABLE',revive='SELF-REVIVE',super='FIELD UPGRADE',killstreak='KILLSTREAK',gear='GEAR',lethal='LETHAL',tactical='TACTICAL',ammo='AMMO',health='ARMOR',token='TOKEN',plunder='CASH',backpack='BACKPACK',weapon='WEAPON',trophy='ITEM',tablet='CONTRACT',objective='ITEM'}
 local NOUSE={valuable=true,trophy=true,objective=true,tablet=true,token=true}
 -- an item by its number: the rows of the BR item table (in a raid with numbers for all of them, runtime/rt.c dmz_item_rows)
 function G.bagItem(id)
  if id<=0 then return end
  local T=G.bagTab
  if not T then
   T={} local f=CSV.BRLootBase.file local C=CSV.BRLootBase.cols local rd={name=C.name,id=C.lootID,icon=C.icon,title=C.title,type=C.type,val=C.value,rar=C.rarity}
   local n=577 for k,fn in pairs(StringTable) do if tostring(k):find('1fd4e49a34dd43ae',1,true) then pcall(function() n=tonumber(fn(f)) or n end) end end
   local own=false
   for i=0,n-1 do local ok,r=pcall(CSV.ReadRowWithFileAndColumns,f,i,rd) local k=ok and type(r)=='table' and tonumber(r.id)
    if k and k>0 and not T[k] then T[k]={ref=tostring(r.name),icon=r.icon,title=r.title,type=tostring(r.type),val=tonumber(r.val) or 0,rar=tonumber(r.rar) or 0} if k>=900000 then own=true end end end
   if own then G.bagTab=T G.log[#G.log+1]='log:dmz backpack: '..n..' rows in the item table' end
  end
  local it=T[id] if not it then
   local ref pcall(function() ref=LOOT.GetItemRef(id) end) it={ref=tostring(ref or id),type='item',val=0,rar=0} pcall(function() it.n=string.upper(LocalizeString(LOOT.GetItemNameByID(id))) end) T[id]=it end
  if not it.n or it.n=='' then
   local nm='' if it.ref:find('^brloot_valuable_') then nm=it.ref:gsub('^brloot_valuable_','') nm=({goldbar='GOLD BAR',gpu='GRAPHICS CARD',vcr='VCR',mre='MRE',gunoil='GUN OIL',gunoil_ancient='ANCIENT GUN OIL',comicbook='COMIC BOOK',comicbook_firsted='FIRST EDITION COMIC',cannedfood='CANNED FOOD',freshwater='FRESH WATER',importedtea='IMPORTED TEA',soothinglotion='SOOTHING LOTION',harddrive='HARD DRIVE',harddrive_encrypted='ENCRYPTED HARD DRIVE',electroniccomponents='ELECTRONIC PARTS',folder='INTEL FOLDER',folder_sensitive='SENSITIVE FOLDER',folder_classified='CLASSIFIED FOLDER',goldfish='GOLDFISH',liquor_premium='PREMIUM LIQUOR',wine_aged='AGED WINE',wine_vintage='VINTAGE WINE',rare_dogbank='RARE DOG BANK',cephalexin='ANTIBIOTICS'})[nm] or string.upper((nm:gsub('_',' ')))
   elseif it.ref:find('^brloot_plate_carrier_') then nm=it.ref:gsub('^brloot_plate_carrier_','') nm=nm=='tempered' and 'TEMPERED VEST' or (nm:gsub('_.*',''))..'-PLATE '..(nm:find('_') and string.upper((nm:gsub('^%d_','')))..' ' or '')..'VEST'
   else pcall(function() nm=LocalizeString(it.title) end) nm=type(nm)=='string' and nm or '' if nm=='' or nm:find('xhash',1,true) or nm:sub(1,1)=='@' then nm=it.ref:gsub('^brloot_',''):gsub('_',' ') end nm=string.upper(nm) end
   if it.ref=='brloot_bunker_blueprints' then nm='WEAPON MANUAL' end it.n=nm
  end
  it.k=KIND[it.type] or 'ITEM' it.use=not NOUSE[it.type]
  return it
 end
 -- what is stored in the backpack: slot 0..8 -> {id,q,it}
 -- [dmzop] places by backpack type (Luka 2026-12-21 / 22: small 6, medium 9, large 12, the last two with a weapon slot; the 12th place: dmz_ddl12)
 G.BAGSZ={[0]=6,[1]=9,[2]=12,[4]=12} function G.bagSize(t) return G.BAGSZ[t] or G.BAGSZ[0] end   -- the same on Android (wzm_android.js SZ)
 -- the worn backpack's type: the omnvar is 0 for one the raid started with (the runtime gives it by size), so that one comes
 -- from the runtime (cfg.dmz_stash.rpack, what this raid started with: 9 medium, 12 large)
 function G.bagType() local t=tonumber(G.omv('ui_loot_backpack_type')) or 0
  if t==0 then local p=0 pcall(function() local c=G.cfg.dmz_stash p=tonumber(c.rpack) or tonumber(c.pack) or 0 end) t=p==G.BAGSZ[2] and 2 or p==G.BAGSZ[1] and 1 or 0 end return t end
 function G.bagStored()
  local t,n={},0
  for i=0,11 do local id,q=0,0 pcall(function() local a=PLAYER_DATA.IO(0,0).dmzBackpack[i] id=tonumber(a.lootID:get()) or 0 q=tonumber(a.quantity:get()) or 0 end)
   if id>0 then t[i]={id=id,q=q,it=G.bagItem(id)} n=n+1 end end
  return t,n
 end
 -- the open chest (nil = none is open)
 function G.bagChest()
  local o=bagOv('loot_container_open') if o==0 then return end
  local c={t=o,list={},n=0}
  for i=0,10 do local v=bagOv('loot_container_item_'..i) if v<0 then v=v+4294967296 end v=v%1048576
   if v>0 then c.list[i]={id=v,q=bagOv('loot_container_quantity_'..i),it=G.bagItem(v)} c.n=c.n+1 end end
  local w=bagOv('loot_container_weapon') if w<0 then w=w+4294967296 end w=w%1048576
  if w>0 then c.list[11]={id=w,q=1,it=G.bagItem(w)} c.n=c.n+1 end
  return c
 end
 function G.bagData()
  local IG=DataSources.inGame local P=IG.player local d={slot={},guns={}}
  local l=G.bagLayer() if not l then return d end
  local function loc(v) if type(v)~='string' or v=='' then return '' end local ok,s=pcall(LocalizeString,v) s=ok and type(s)=='string' and s or v if s:find('xhash',1,true) or s:sub(1,1)=='@' then return '' end return string.upper(s) end
  local inL=G.dmzInsured()
  for i=1,3 do
   local w=P.weapons[i] or P.weapons[tostring(i)]
   local base=w and bagVal(function() return w.baseWeapon end)
   if type(base)=='string' and base~='' and not base:find('gunless',1,true) and not base:find('me_fists',1,true) then
    local ref=base:gsub('_mp$','') local g={ref=ref}
    local ok,v=pcall(WEAPON.GetName,ref) g.n=ok and loc(v) or '' if g.n=='' then g.n=string.upper(ref) end
    for k,q in ipairs(inL) do if g.n==q[2] or ref==q[1] then g.n=q[2];g.ins=true;table.remove(inL,k) break end end
    g.c=BAGCLASS[tostring(bagVal(function() return w.class end))] or 'WEAPON'
    g.a=tonumber(bagVal(function() return w.ammoInClip end)) or 0 g.r=tonumber(bagVal(function() return w.ammoNotInClip end)) or 0
    local key='wImg_'..ref local m=G[key]
    if m==nil then
     local function pic(f) local ok2,r=pcall(f,ref) if ok2 and type(r)=='string' and r~='' and r~='white' and r~='ui_shared_transparent' then return r end end
     m=pic(WEAPON.GetProgressionImage) or pic(WEAPON.GetImage) or false G[key]=m
    end
    g.m=m d.guns[i]=g
   end
  end
  for i=3,10 do
   local b=l.inventoryButtons and l.inventoryButtons[i] local s={n=BAGNAME[i],k=tonumber(l.slotContents and l.slotContents[i]) or 0}
   if b then pcall(function() s.m=b:GetIconImage() end) s.t=tostring(b._countValue or s.k):gsub('%s','') end
   if i==10 then s.k=l._hasGasMask and 1 or 0 end
   d.slot[i]=s
  end
  d.p=G.exfilPlates or 0 d.pm=math.max(G.gearMax or 0,G.vestLvl or 0,d.p)
  local function eq(e) local n=tonumber(bagVal(function() return e.numCharges end)) or 0 local m=bagVal(function() return e.icon end) if n>0 and type(m)=='string' and m~='specialty_ks_null' then return {n=loc(bagVal(function() return e.name end)),k=n,m=m} end end
  d.tac=P.secondaryEquipment and eq(P.secondaryEquipment) d.let=P.primaryEquipment and eq(P.primaryEquipment)
  local fi=bagVal(function() return P.super.superMeterImageLarge end)
  if type(fi)=='string' and fi~='' and fi~='specialty_ks_null' then d.fld={n=loc(bagVal(function() return P.super.superMeterName end)),m=fi} end
  local si=bagVal(function() return IG.MP.streakList.streakIcon1 end)
  if type(si)=='string' and si~='' and si~='specialty_ks_null' then d.ks={n=loc(bagVal(function() return IG.MP.streakList.streakName1 end)),m=si} end
  d.rev=bagVal(function() return P.playerStatus.hasSelfReviveToken end)==true
  d.it,d.itn=G.bagStored() d.ch=G.bagChest()
  d.bt=G.bagType() d.bs=G.bagSize(d.bt)
  return d
 end
 -- ===== [raidend] the end of a DMZ raid (Luka 2026-12-18: "when exfiling or being eliminated remove the placement text and
 -- use a extraction successful or squad eliminated text instead, after a successful exfil you should be shown whats inside
 -- your inventory") =====================================================================================================
 -- The game's own squad-out layer (SquadEliminatedLayer: PLACED 19TH, then the match summary with the placement) stays
 -- invisible in DMZ; this page comes up in its place. What was carried is read while standing in the zone (9 of 10 s, when
 -- the runtime saves it too): after that the HUD shows the player being watched.
 function G.raidShow(out)
  local r=G.raid r.out=out r.shown=true
  local root=LUI.primaryRoot if not root then return end
  if G.bagO then G.bagClose() end
  local GRY,TXT,PAN,ACC,RED,GRN=10066329,15263976,1579290,15000660,12595240,5025616
  local ok=out=='exfil'
  local o=LUI.UIElement.new() o.id='WZMRaidEnd' o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
  rect(o,-2400,-1400,4800,2800,0,0.95)
  colored(text(o,ok and 'EXTRACTION SUCCESSFUL' or 'SQUAD ELIMINATED',-900,ok and -440 or -170,1800,110,100,false),ok and ACC or RED)
  rect(o,-160,ok and -322 or -52,320,6,ok and ACC or RED,1)
  if ok then
   colored(text(o,'WHAT YOU CARRIED OUT',-900,-296,1800,34,28,false),TXT)
   local s=r.snap or {guns={},bag={},vest=0}
   local rows={} for _,g in ipairs(s.guns) do rows[#rows+1]={'WEAPON',g.n,g.ins and 'INSURED' or nil,ACC} end
   if s.vest>0 then rows[#rows+1]={'PLATE CARRIER',s.vest..'-PLATE VEST',nil,7123199} end
   if (s.pack or 0)>G.BAGSZ[0] then rows[#rows+1]={'BACKPACK',G.dbPackName(s.pack),nil,GRN} end
   if #rows==0 then rows[1]={'WEAPON','NOTHING',nil,4210752} end
   local gap=16 local w=math.min(380,1800/#rows-gap) local x0=-(#rows*w+(#rows-1)*gap)/2
   for i,q in ipairs(rows) do local x=x0+(i-1)*(w+gap)
    rect(o,x,-236,w,110,PAN,0.95) rect(o,x,-236,6,110,q[4],1)
    colored(text(o,q[1]..(q[3] and '  |  '..q[3] or ''),x+22,-224,w-34,22,18,true),GRY) text(o,q[2],x+22,-184,w-34,38,28,true) end
   local n,worth=#s.bag,0 for _,b in ipairs(s.bag) do worth=worth+(b.val or 0)*(b.q or 1) end
   colored(text(o,'BACKPACK  |  '..n..(n==1 and ' ITEM' or ' ITEMS')..(worth>0 and '  |  WORTH $'..worth or ''),-900,-92,1800,30,24,false),TXT)
   if n==0 then colored(text(o,'EMPTY',-900,0,1800,34,28,false),GRY) end
   local tg=14 local tw=math.min(176,math.floor((1800+tg)/math.max(n,1))-tg) local tx=-(n*tw+(n-1)*tg)/2
   for i,b in ipairs(s.bag) do local x=tx+(i-1)*(tw+tg)
    rect(o,x,-48,tw,170,PAN,0.95) rect(o,x,118,tw,4,GRN,1)
    if b.icon then local e=LUI.UIImage.new() e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,(x+tw/2-46)*_1080p,(x+tw/2+46)*_1080p,-38*_1080p,54*_1080p)
     if pcall(function() e:setImage(type(b.icon)=='string' and RegisterMaterial(b.icon) or b.icon) end) then o:addElement(e) end end
    if (tonumber(b.q) or 1)>1 then colored(text(o,'x'..b.q,x+tw-62,-42,54,24,20,true),TXT) end
    local nm=tostring(b.n or 'ITEM') local mx=math.floor(tw/9.7) if #nm>mx then nm=nm:sub(1,mx-1)..'.' end colored(text(o,nm,x+4,80,tw-8,22,16,false),TXT) end
   colored(text(o,(s.cash or 0)>0 and G.dbMoney(s.cash)..' GO TO THE BANK  |  THE REST IS IN YOUR STASH' or 'IT IS IN YOUR STASH NOW',-900,156,1800,28,22,false),(s.cash or 0)>0 and ACC or GRY)
  else
   colored(text(o,'WHAT YOU BROUGHT IN AND FOUND IS LOST',-900,-20,1800,34,28,false),TXT)
   if r.ins and r.ins~='' then colored(text(o,'INSURED AND BACK IN YOUR STASH: '..r.ins,-900,24,1800,28,22,false),GRY) end
  end
  local by,left=ok and 250 or 130,type(G.cfg)=='table' and tonumber(G.cfg.dmz_left) or 0 r.left0=left
  if left>0 then   -- [dmzguest] the raid runs on this device: a button to let it go on
   colored(text(o,(left==1 and 'A FRIEND IS' or left..' FRIENDS ARE')..' STILL IN THE RAID: IT ENDS FOR THEM WHEN YOU LEAVE. THEY GET BACK WHAT THEY BROUGHT IN',-900,by-44,1800,28,22,false),ACC)
   button(o,'WZMRaidMenu','MAIN MENU',20,by,440,80,false,function() G.raidLeave() end,36)
   button(o,'WZMRaidStay','KEEP THE RAID RUNNING',-460,by,460,80,true,function() G.raidStay() end,32)
  else button(o,'WZMRaidMenu','MAIN MENU',-220,by,440,80,true,function() G.raidLeave() end,36) end
  root:addElement(o) G.raidO=o G.navFocus.aar=left>0 and 'WZMRaidStay' or 'WZMRaidMenu'
  G.log[#G.log+1]='log:raid end page: '..out..(ok and r.snap and (', '..#r.snap.guns..' guns, '..r.snap.vest..' plates vest, '..#r.snap.bag..' backpack items') or '')
 end
 function G.raidStay()   -- the host is out, the friends play on: the page goes, the game shows another player; LEAVE GAME is in the pause menu
  local o=G.raidO G.raidO=nil if o then G.navItems[o]=nil pcall(function() o:RemoveFromParent() end) end
  G.log[#G.log+1]='log:raid end: the host stays, the raid goes on'
 end
 function G.raidLeave()
  if G.raid.left and G.bagNow()-G.raid.left<5 then return end
  G.raid.left=G.bagNow() G.log[#G.log+1]='log:raid end: main menu'
  local role='solo' pcall(function() role=G.lobbyRole() end)
  local f=G.lvOrig local ok,err=false,'no leave function' if f then ok,err=pcall(f,role=='solo','DMZRaidOver') end
  if not ok then G.log[#G.log+1]='log:raid end: leaving failed: '..tostring(err) end
 end
 function G.raidTick(cfg)
  local x=type(cfg)=='table' and type(cfg.exfil)=='table' and cfg.exfil
  local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end)
  if not ig then G.raid=nil G.scanMem=nil if G.raidO then local o=G.raidO G.raidO=nil G.navItems[o]=nil pcall(function() o:RemoveFromParent() end) end return end
  if x and not G.raid then G.raid={} end
  local r=G.raid if not r then return end
  pcall(function() local c=LUI.primaryRoot:getFirstChild() while c do if c.id=='SquadEliminatedLayer' and c:GetAlpha()~=0 then c:SetAlpha(0) end c=c:getNextSibling() end end)
  if r.shown then   -- [dmzguest] the last friend is out: the page without the question (again, when it was put away)
   local left=type(cfg)=='table' and tonumber(cfg.dmz_left) or 0
   if (r.left0 or 0)>0 and left~=r.left0 then r.lfN=(r.lfN or 0)+1 if r.lfN>10 then r.lfN=nil
     if G.raidO or left==0 then local o=G.raidO G.raidO=nil if o then G.navItems[o]=nil pcall(function() o:RemoveFromParent() end) end G.raidShow(r.out) else r.left0=left end end else r.lfN=nil end
   return end
  local t=x and tonumber(x.t) or -1
  local inL=G.dmzInsured() if #inL>0 then local q={} for k,v in ipairs(inL) do q[k]=v[2] end r.ins=table.concat(q,', ') end
  if t>=0 and t<9 then local was={} for _,g in ipairs(t>0 and r.snap and r.snap.guns or {}) do if g.ins then was[g.n]=true end end   -- the stash can be saved a moment before the last picture here: the gun is not "in the raid" any more, its label stays
   r.seen=nil r.snap={guns={},bag={},vest=math.max(0,math.floor(tonumber(G.gearMax) or 0)),cash=0} pcall(function() local v=G.cfg.dmz_stash.vest if r.snap.vest==tonumber(v) then r.snap.vest=r.snap.vest-(tonumber(G.cfg.dmz_ops.vp) or 0) end end)   -- PLATED's plate does not come home
   pcall(function() r.snap.cash=G.bagCash() or 0 end) pcall(function() r.snap.pack=G.bagSize(G.bagType()) end)
   for _,n in ipairs(G.bagGuns or {}) do local m=false for k,q in ipairs(inL) do if n==q[2] or (G.insHud and G.insHud[n]) then m=true table.remove(inL,k) break end end r.snap.guns[#r.snap.guns+1]={n=n,ins=m or was[n] or false} end
   local b=G.bagStored() for i=0,11 do local e=b[i] if e and e.it then r.snap.bag[#r.snap.bag+1]={n=e.it.n,q=e.q,icon=e.it.icon,val=e.it.type=='plunder' and 10 or e.it.type=='valuable' and e.it.val or 0} end end
  elseif t>=9 and not r.seen then r.seen=G.bagNow() end
  if r.seen and x and t<0 and G.bagNow()-r.seen<1.5 then r.seen=nil end   -- left the zone in the last second
  local gone=bagOv('ui_br_squad_eliminated_active')~=0
  local over=false pcall(function() over=DataSources.inGame.MP.match.matchOver:GetValue(0)==true end)
  if r.seen and (gone or over or G.bagNow()-r.seen>3) then G.raidShow('exfil')
  elseif gone or over then G.raidShow('out') end
 end
 -- [raidend] PC mouse (Luka 2026-12-20: "after being eliminated, the main menu button does not work"): in a match LUI gets no mouse
 -- input (the touch HUD under the page takes the click, as under the Survival shop), so while the page is up the runtime keeps
 -- clicks from becoming touches (touch_block) and reports them (click_seq / click_x / click_y / click_ar); they are hit-tested
 -- here against the page's buttons (Android since 2026-12-22: taps did not reach the page either). A controller keeps working through pad_nav (G.navEvent).
 function G.raidClick(cfg)
  local want=G.raidO and 1 or 0 local now=G.bagNow()
  if want~=G.raidTb or (want==1 and now-(G.raidTbT or 0)>2) then G.raidTb=want G.raidTbT=now G.pending[#G.pending+1]=(G.android and 'set:raid_touch=' or 'set:touch_block=')..want end   -- Android: the same for a finger (wzm_android.js raidTouch)
  local cq=type(cfg)=='table' and tonumber(cfg.click_seq) or nil
  if not cq then return end
  local o=G.raidO
  if o and G.raidCq and cq~=G.raidCq then
   local x,y,ar=tonumber(cfg.click_x),tonumber(cfg.click_y),tonumber(cfg.click_ar) or 16/9
   if x and y then local px,py=(x-0.5)*1080*ar,(y-0.5)*1080 local hit
    for _,it in ipairs(G.navItems[o] or {}) do if px>=it.x and px<=it.x+it.w and py>=it.y and py<=it.y+it.h then hit=it break end end
    G.log[#G.log+1]=string.format('log:raid end: click at %.0f %.0f%s',px,py,hit and (' on '..hit.id) or '')
    if hit then G.navFocus.aar=hit.id pcall(hit.action) end
   end
  end
  G.raidCq=cq
 end
 function G.bagClose() local o=G.bagO G.bagO=nil G.bagSig=nil G.scan=nil G.scanE=nil G.bagE=nil G.bagD=nil if o then G.navItems[o]=nil pcall(function() o:RemoveFromParent() end) end end
 -- what the selected tile can do: a list of {key, label, function}
 function G.bagActs(i)
  local d=G.bagD local t={} if not d or not i then return t end
  local l=G.bagLayer() if not l then return t end
  local function try(all) local ok,err=pcall(function() if all then l:TryDropAllSlot(i) else l:TryDropSlot(i) end end) G.log[#G.log+1]='log:dmz backpack drop '..i..(all and ' all' or ' some')..(ok and '' or ' failed: '..tostring(err)) end
  if i==1 or i==2 then local g=d.guns[i] if g then t[1]={'X','DROP GUN',function() try(true) end} if g.r>0 then t[2]={'Y','DROP AMMO',function() G.bagAmmo(i) end} end end
  elseif i==8 or i==9 then if d.slot[i] and d.slot[i].k>0 then t[1]={'A','DROP SOME',function() try(false) end} t[2]={'X','DROP ALL',function() try(true) end} end
  elseif i>=20 and i<=31 then local s=d.it[i-20] if s then
   if s.it and s.it.use then t[1]={'A',s.it.type=='plate_carrier' and 'WEAR' or 'USE',function() G.bagCmd('backpack_equip',2560+i-20) end} end
   t[#t+1]={'X',s.q>1 and 'DROP ALL' or 'DROP',function() G.bagCmd(s.q>1 and 'drop_all_items' or 'drop_item',2560+i-20) end} end
  elseif i>=40 and d.ch then
   if d.ch.list[i-40] then t[1]={'A','TAKE',function() G.bagTake(i-40) end} end
   if d.ch.n>0 then t[#t+1]={'X','TAKE ALL',function() G.bagTakeAll() end} end
  end
  return t
 end
 function G.bagAct(key,i) for _,a in ipairs(G.bagActs(i or G.bagSel)) do if a[1]==key then a[3]() G.bagSig=nil return true end end end
 -- the spare rounds of gun 1 / 2 to the ground: the script's own command drops one pack's worth per call
 function G.bagAmmo(i) local g=G.bagD and G.bagD.guns[i] if g and g.r>0 then G.bagAmmoT={i=i,r=g.r,n=0} G.bagCmd('drop_stock_ammo',i-1) end end
 -- the script throws away what does not fit into a full backpack: such a thing stays in the chest, with a hint
 -- seconds, from the ticks (5 a second): os.clock is CPU time on Android and runs away there
 function G.bagNow() return (G.tkN or 0)/5 end
 local NOBAG={health=true,plunder=true,weapon=true,token=true}
 function G.bagRoom() local _,n=G.bagStored() local k=0 for _,t in ipairs(G.bagPend or {}) do if G.bagNow()-t<0.7 then k=k+1 end end return ((G.bagD and G.bagD.bs) or G.BAGSZ[0])-n-k end
 local function bagBig(e) local r=e and e.it and e.it.ref or '' local z=r=='brloot_backpack_large' and G.BAGSZ[2] or r=='brloot_backpack_medium' and G.BAGSZ[1] or 0 return z>((G.bagD and G.bagD.bs) or G.BAGSZ[0]) and z or nil end
 -- armor plates: 5 in the pocket (taken = put on the belt), then 5 to a place in the backpack
 local function bagPl(e) return e and e.it and e.it.ref=='brloot_armor_plate' end
 local function plPocket() local s=G.bagD and G.bagD.slot[8] return (s and s.k or 0)<5 end
 local function plStack() for _,s in pairs((G.bagStored())) do if bagPl(s) and s.q<5 then return true end end end
 local function bagIn(e,i) if bagPl(e) then return not plPocket() and not plStack() end return i<11 and not (e and e.it and NOBAG[e.it.type]) end
 function G.bagTake(i,sure)
  local d=G.bagD local e=d and d.ch and d.ch.list[i] if not e or not G.scanOk(i) then return end   -- [dmzop] not found yet
  if bagBig(e) then return G.bagCmd('equip_loot_container',i) end   -- a bigger backpack goes on at once
  if bagPl(e) and plPocket() then return G.bagCmd('equip_loot_container',i) end
  if bagIn(e,i) and (not sure or bagPl(e)) then
   if G.bagRoom()<=0 then G.bagFullT=G.bagNow() G.bagSig=nil return end
   local p={} for _,t in ipairs(G.bagPend or {}) do if G.bagNow()-t<0.7 then p[#p+1]=t end end p[#p+1]=G.bagNow() G.bagPend=p end
  G.bagCmd('loot_all_container',i==11 and 100 or i) end
 -- [takeall] a gun taken with both gun slots full changes places with the one in the player's hands, which then lies on the ground
 -- (an uninsured one could be lost that way): TAKE ALL fills the free gun slots only and leaves the other guns in the chest. A gun
 -- taken by itself (TAKE, a double click) still swaps.
 local function bagGun(e,i) return e and (i==11 or (e.it and e.it.type=='weapon')) and true or false end
 function G.bagGunRoom() local g=G.bagD and G.bagD.guns or {} return (g[1] and 0 or 1)+(g[2] and 0 or 1) end
 function G.bagTakeAll()
  local c=G.bagD and G.bagD.ch if not c then return end
  local room,big,q=G.bagRoom(),nil,{} local gr=G.bagGunRoom()
  for i=0,11 do local z=G.scanOk(i) and bagBig(c.list[i]) if z and z>(big and big.z or 0) then big={i=i,z=z} end end
  if big then room=room+big.z-((G.bagD and G.bagD.bs) or G.BAGSZ[0]) q[1]=big.i end
  for _,i in ipairs({11,0,1,2,3,4,5,6,7,8,9,10}) do local e=G.scanOk(i) and c.list[i] if e and not (big and (big.i==i or bagBig(e))) then
   if bagGun(e,i) then if gr>0 then gr=gr-1 q[#q+1]=i else G.bagGunT=G.bagNow() end
   elseif not bagIn(e,i) then q[#q+1]=i elseif room>0 then room=room-1 q[#q+1]=i else G.bagFullT=G.bagNow() end end end
  G.bagQ=q G.bagSig=nil end
 -- the game's own close button
 function G.bagShut(why)
  if G.bagD and G.bagD.ch then G.bagAuto=nil G.bagCmd('close_loot_container',0) end
  local _,w=G.bagLayer() local c=w and bagKid(w,'Close')
  if c then pcall(function() c:processEvent({name='button_action',controller=0,target=c}) end) G.log[#G.log+1]='log:dmz backpack closed with '..why end
 end
 -- [dmzop] searching a chest takes time (Luka 2026-12-21: "scanning containers takes time per item and its rarity"): the items
 -- show one at a time, the gun at once; common 0.5 s, uncommon 1, rare 1.5, epic 2.5, legendary 4 (QUICK SEARCH: half).
 -- What was found stays found while the same chest is open again (same items, or fewer after taking some).
 G.SCANT={[0]=0.5,[1]=1,[2]=1.5,[3]=2.5,[4]=4}
 function G.scanKey(ch) local t={} for i=0,11 do local e=ch.list[i] t[#t+1]=e and tostring(e.id) or '-' end return table.concat(t,',') end
 function G.scanStep(ch)
  if not ch then G.scan=nil return end
  local now=G.bagNow() G.scanMem=G.scanMem or {}
  local sc=G.scan local key=G.scanKey(ch)
  if not sc then sc={rev=G.scanMem[key] or {},t=now} G.scan=sc end
  if not sc.cnt and next(ch.list) then sc.cnt=true if not G.scanMem[key] then G.pending[#G.pending+1]='dmzo:c;c' end end   -- raid XP once for a chest, not every time it is opened again
  if sc.key and sc.key~=key then G.scanMem[sc.key]=nil end sc.key=key G.scanMem[key]=sc.rev
  if ch.list[11] then sc.rev[11]=true end
  local i for j=0,10 do if not i and ch.list[j] and not sc.rev[j] then i=j end end
  if not i then sc.cur=nil sc.f=0 return end
  if sc.cur~=i then sc.cur=i sc.t=now end
  local e=ch.list[i] local dur=(G.SCANT[e.it and e.it.rar or 0] or 1)*(G.dopHas(G.dopRaid(),'dmz_quicksearch') and 0.5 or 1)
  sc.f=math.min(1,(now-sc.t)/dur)
  if sc.f>=1 then sc.rev[i]=true G.log[#G.log+1]='log:dmz search: item '..i..' found ('..tostring(e.it and e.it.n)..', rarity '..tostring(e.it and e.it.rar)..', '..dur..' s)' sc.cur=nil sc.f=0 end
 end
 function G.scanOk(i) local sc=G.scan return i==11 or (sc and sc.rev[i]) and true or false end
 function G.scanLeft(ch) local n,m=0,0 for i=0,11 do if ch.list[i] then m=m+1 if G.scanOk(i) then n=n+1 end end end return n,m end
 -- the page (Luka 2026-12-21: "the backpack menu should look more like one", drafts approved): the backpack drawn as a bag in
 -- the middle (top pocket: plates and cash, then its places), ON SOLDIER on the left, the guns on the right; with a chest
 -- open the bag moves left and the chest takes the right side.
 function G.bagDraw(l,d)
  local GRY,TXT,TILE,EDGE,DIM,TAG,RED,BLU,YEL,BAG=10066329,15263976,3092271,6316128,5263440,13224393,9056798,2907050,15000660,1842718
  local E=INVENTORY and INVENTORY.EMPTY_SLOT_ICON or {}
  local old=G.bagO
  local o=LUI.UIElement.new();o.id='WZMDmzBag';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
  local function gpic(m,x,y,w,h,a) if not m then return end local pw=math.min(w,h*2) return G.uimg(o,m,x+(w-pw)/2,y+(h-pw/2)/2,pw,pw/2,a) end   -- [dmzop] gun pictures are 2:1 (Luka 2026-12-22: "the icons are squished or stretched")
  local function pic(m,x,y,w,h,a) if not m then return end local e=LUI.UIImage.new();e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
   if not pcall(function() e:setImage(type(m)=='string' and RegisterMaterial(m) or m) end) then return end e:SetAlpha(a or 1) o:addElement(e) return e end
  local function lab(v,x,y,w,size,c,left) return colored(text(o,v,x,y,w,size+4,size,left),c or TXT) end
  local function cap(v,x,y,w,c) return lab(v,x,y,w,18,c or GRY,true) end
  local function frame(x,y,w,h,on,c) local cc,a=on and 16777215 or (c or EDGE),on and 1 or 0.55 local t=on and 3 or 1.5
   rect(o,x,y,w,t,cc,a) rect(o,x,y+h-t,w,t,cc,a) rect(o,x,y,t,h,cc,a) rect(o,x+w-t,y,t,h,cc,a) end
  local function tile(i,x,y,w,h,full) rect(o,x,y,w,h,TILE,full and 0.78 or 0.42) frame(x,y,w,h,i and i==G.bagSel)
   if i then hit(o,'WZMBag'..i,x,y,w,h,function()
    local now=G.bagNow() local two=G.bagTapI==i and now-(G.bagTapT or -9)<0.7 G.bagTapI=i G.bagTapT=now
    G.bagSel=i G.navFocus.bag='WZMBag'..i G.bagSig=nil
    if two then G.bagTapI=nil if i<=2 then G.bagAct('Y',i) elseif i>=20 then G.bagAct('A',i) end end end) end end
  local function item(i,x,y,w,h,s) tile(i,x,y,w,h,s~=nil) if not s then return end local it=s.it or {n='ITEM',rar=0}
   local z=h>160 and 120 or math.min(76,h-54) if tostring(it.icon):find('icon_weapon_',1,true) then gpic(it.icon,x+10,y+8,w-20,h-50) else pic(it.icon,x+(w-z)/2,y+(h-44-z)/2+4,z,z) end   -- a gun: 2:1, everything else is square
   rect(o,x+3,y+h-6,w-6,4,RARCOL[it.rar] or RARCOL[0],1)
   local n=it.n or '' if #n>17 then n=n:sub(1,16)..'.' end lab(n,x+10,y+h-36,w-16,16,TXT,true)
   if it.type=='plunder' then colored(text(o,'$'..s.q*10,x+w-96,y+6,88,24,19,false),TXT)   -- cash counts in tens
   elseif s.q>1 then colored(text(o,'x'..s.q,x+w-58,y+6,52,24,19,false),TXT) end end
  rect(o,-1800,-900,3600,1800,394758,0.93)
  local ch=d.ch
  -- top: the name, the exfil and the health (kept up to date without a new page)
  lab(ch and 'LOOTING' or 'BACKPACK',-904,-512,600,52,TXT,true)
  G.bagE={x=lab('',300,-500,604,26,15000660,false),hp=lab('',300,-466,604,19,GRY,false)}
  -- the bag (Luka 2026-12-21, after MWIII's backpack screen: "use the currently equipped backpack as backdrop", "it should be
  -- transparent", "small 6 slots, medium 9 and big one 12 with a weapon slot on both medium and large"): the worn backpack's
  -- picture faded behind a see-through grid; on top the pocket (plates, cash), then its places, 3 to a row, then the
  -- weapon slot (the stowed gun) for the medium and the large one. The large one has 12 places.
  local BX=ch and -904 or -330 local BW=660 local BY=-410
  local big=d.bt==1 or d.bt==2 or d.bt==4 local rows=math.ceil(d.bs/3) local tw,th=192,(rows>3 and 120 or 140)
  local GH=big and 132 or 0 local BH=172+rows*(th+10)+(big and GH+14 or 0)
  local pz=d.bt==2 and 980 or big and 900 or 760
  pic(d.bt==2 and 'hud_icon_loot_backpack_large' or 'hud_icon_loot_backpack_medium',BX+BW/2-pz/2,BY+BH/2-pz/2-20,pz,pz,0.09)
  rect(o,BX,BY,BW,BH,394758,0.35) frame(BX,BY,BW,BH,false)
  cap((({[1]='MEDIUM',[2]='LARGE',[3]='SECURE',[4]='SCAVENGER'})[d.bt] or 'SMALL')..' BACKPACK',BX+24,BY+16,400,TXT)
  lab(d.itn..' / '..d.bs,BX+BW-180,BY+14,156,20,d.itn>=d.bs and 16750592 or GRY,false)
  for k=1,2 do local i=k+7 local s=d.slot[i] or {k=0,t='0'} local x=BX+24+(k-1)*312
   tile(i,x,BY+52,300,96,s.k>0) pic(s.m,x+12,BY+64,72,72,s.k>0 and 1 or 0.3)
   cap(k==1 and 'ARMOR PLATES' or 'CASH',x+96,BY+66,190) lab(s.t or tostring(s.k),x+96,BY+92,190,32,s.k>0 and TXT or GRY,true)
   if k==1 then rect(o,x,BY+144,300,4,BLU,1) end end
  for i=0,d.bs-1 do local x,y=BX+24+(i%3)*(tw+12),BY+166+math.floor(i/3)*(th+10) item(20+i,x,y,tw,th,d.it[i]) end
  for i=d.bs,11 do if d.it[i] then local x,y=BX+24+(i%3)*(tw+12),BY+166+math.floor(i/3)*(th+10) item(20+i,x,y,tw,th,d.it[i]) end end
  if big then local g=d.guns[3] local y=BY+166+rows*(th+10)+4 local W2=BW-48
   cap('WEAPON SLOT',BX+24,y,300)
   tile(nil,BX+24,y+26,W2,GH-26,g~=nil)
   if g then gpic(g.m,BX+24+W2/2-150,y+30,300,GH-34) lab(g.n,BX+40,y+GH-34,400,20,TXT,true) rect(o,BX+27,y+GH-6,W2-6,4,g.ins and BLU or RARCOL[2],1)
   else gpic(E.WEAPON_PRIMARY,BX+24+W2/2-90,y+36,180,90,0.25) end end
  if ch then   -- the right: the chest, searched one item at a time
   local n,m=G.scanLeft(ch) local X,W=-180,1084
   lab(ch.n>0 and 'LOOT CACHE' or 'EMPTY',X,-400,W,40,TXT,true)
   local full=ch.n>0 and G.bagFullT and G.bagNow()-G.bagFullT<3
   local gun=ch.n>0 and G.bagGunT and G.bagNow()-G.bagGunT<4   -- [takeall]
   cap(full and 'BACKPACK IS FULL, DROP SOMETHING FIRST' or gun and 'BOTH GUN SLOTS ARE FULL, THE GUN STAYS HERE. TAKE IT BY ITSELF TO SWAP' or n<m and ('SEARCHING  '..n..' / '..m) or ch.n>0 and ('ALL FOUND  '..n..' / '..m..'  |  '..(G.android and 'TAP' or 'CLICK')..' AN ITEM TWICE TO TAKE IT') or 'NOTHING LEFT IN IT',X,-346,W,(full or gun) and 16750592 or n<m and YEL or GRY)
   rect(o,X,-316,W,6,EDGE,0.5) if m>0 then rect(o,X,-316,W*n/m,6,YEL,1) end
   local sc=G.scan or {} G.scanE=nil
   local k=0 for _,i in ipairs({11,0,1,2,3,4,5,6,7,8,9,10}) do local s=ch.list[i] if s and k<12 then
    local x,y=X+(k%4)*(260+14),-290+math.floor(k/4)*(200+14) k=k+1
    if G.scanOk(i) then item(40+i,x,y,260,200,s)
    elseif sc.cur==i then local c=RARCOL[s.it and s.it.rar or 0] or RARCOL[0] rect(o,x,y,260,200,TILE,0.6) frame(x,y,260,200,false,c)
     lab('SEARCHING',x,y+70,260,22,c,false) rect(o,x+20,y+120,220,6,EDGE,0.6) G.scanE={e=rect(o,x+20,y+120,220*(sc.f or 0),6,c,1),x=x+20,y=y+120,w=220,h=6}
    else rect(o,x,y,260,200,394758,0.6) frame(x,y,260,200,false) lab('?',x,y+66,260,52,DIM,false) end end end
   for j=k,3 do rect(o,X+j*274,-290,260,200,394758,0.35) end
  else
   -- the left: ON SOLDIER
   local X=-904 cap('ON SOLDIER',X,-400,400)
   local rows={{d.pm>0 and 'hud_icon_loot_armor_plate' or E.ARMOR,d.pm>0,'VEST',d.pm>0 and (d.p..' / '..d.pm..' PLATES') or 'NONE'},
    {d.slot[10] and d.slot[10].m or E.GAS_MASK,d.slot[10] and d.slot[10].k>0,'GAS MASK',d.slot[10] and d.slot[10].k>0 and d.slot[10].t or 'NONE'},
    {E.SELF_REVIVE,d.rev,'SELF-REVIVE',d.rev and '1' or 'NONE'},
    {d.ks and d.ks.m or E.KILLSTREAK,d.ks~=nil,'KILLSTREAK',d.ks and d.ks.n or 'NONE'},
    {d.tac and d.tac.m or E.TACTICAL,d.tac~=nil,'TACTICAL',d.tac and (d.tac.n..'  x'..d.tac.k) or 'NONE'},
    {d.let and d.let.m or E.LETHAL,d.let~=nil,'LETHAL',d.let and (d.let.n..'  x'..d.let.k) or 'NONE'},
    {d.fld and d.fld.m or E.FIELD_UPGRADE,d.fld~=nil,'FIELD UPGRADE',d.fld and d.fld.n or 'NONE'}}
   for k,r in ipairs(rows) do local y=-366+(k-1)*92
    rect(o,X,y+88,520,1,EDGE,0.6) pic(r[1],X,y+12,64,64,r[2] and 1 or 0.3)
    lab(r[3],X+80,y+14,420,20,r[2] and TXT or GRY,true) lab(r[4],X+80,y+44,420,18,GRY,true)
    if k==1 and d.pm>0 then for j=1,d.pm do rect(o,X+400+(j-1)*34,y+20,28,10,j<=d.p and BLU or DIM,1) end end end
   -- the right: the guns
   local GX=380 cap('WEAPONS',GX,-400,520)
   local small=not (d.bt==1 or d.bt==2 or d.bt==4)
   for i=1,(small and d.guns[3]) and 3 or 2 do local g=d.guns[i] local y=-366+(i-1)*226 local h=i==3 and 150 or 212
    tile(i<=2 and i or nil,GX,y,524,h,g~=nil)
    if g then cap(i==3 and 'STOWED' or g.c,GX+16,y+12,300) if i<=2 then colored(text(o,g.a..' / '..g.r,GX+300,y+12,208,24,20,false),TXT) end
     gpic(g.m,GX+112,y+(i==3 and 22 or 32),300,i==3 and 88 or 134) lab(g.n,GX+16,y+h-46,380,24,TXT,true)
     if i<=2 then rect(o,GX+380,y+h-46,128,30,g.ins and BLU or RED,0.95) lab(g.ins and 'INSURED' or 'CONTRABAND',GX+380,y+h-42,128,16,TXT,false) end
     rect(o,GX+3,y+h-6,518,4,g.ins and BLU or RARCOL[2],1)
    else pic(i==2 and E.WEAPON_SECONDARY or E.WEAPON_PRIMARY,GX+170,y+40,180,90,0.3) cap(i==3 and 'NO STOWED GUN' or 'EMPTY',GX+16,y+12,300) end end
  end
  -- below: what is selected, and what can be done with it
  local i=G.bagSel local pad=G.navShown and true or false local acts=G.bagActs(i)
  local nm,sub='SELECT AN ITEM',nil
  if i and i<=2 then nm=d.guns[i] and d.guns[i].n or 'EMPTY' if d.guns[i] and d.guns[i].r>0 then sub=pad and '' or 'TAP IT TWICE TO DROP ITS AMMO' end
  elseif i and i<20 then local s=d.slot[i] nm=s and (s.k>0 and (s.n..'   '..tostring(s.t)) or s.n..'   NONE') or 'EMPTY'
  elseif i and i>=40 and not G.scanOk(i-40) then nm='STILL SEARCHING'
  elseif i then local s=i<40 and d.it[i-20] or i>=40 and ch and ch.list[i-40] or nil
   nm=s and s.it and s.it.n..(s.it.type=='plunder' and '   $'..s.q*10 or s.q>1 and '   x'..s.q or '') or 'EMPTY'
   if s and s.it then sub=s.it.k..(s.it.val>0 and s.it.type=='valuable' and '  |  WORTH $'..s.it.val or '') end end
  lab(nm,-904,462,900,26,#acts>0 and TXT or GRY,true) if sub then lab(sub,-904,496,900,17,GRY,true) end
  local function btn(id,v,x,w,fn) rect(o,x,460,w,56,TILE,0.95) frame(x,460,w,56,false) lab(v,x,474,w,22,TXT)
   local e=hit(o,id,x,460,w,56,fn) local n=G.navItems[o] if n then n[#n]=nil end return e end   -- not for the controller: it has A / X / Y / B
  for k,a in ipairs(acts) do btn('WZMBagAct'..k,(pad and '('..a[1]..')  ' or '')..a[2],674-(#acts-k+1)*250,240,function() a[3]() G.bagSig=nil end) end
  btn('WZMBagClose',(pad and '(B)  ' or '')..'CLOSE',674,230,function() G.bagShut('its button') end)
  l:addElement(o) G.bagO=o
  if old then G.navItems[old]=nil pcall(function() old:RemoveFromParent() end) end
 end
 function G.bagTick(hud,x)
  local l,w if hud and x then pcall(function() l,w=G.bagLayer() end) end
  G.bagOn=(hud and x) and true or false
  -- the page at once when the game opens its inventory, not only at the next tick
  local M=LUI.MobileInventoryLayer
  if x and type(M)=='table' and type(M.Show)=='function' and M.Show~=G.bagShowW then local prev=M.Show
   G.bagShowW=function(...) local r=prev(...) local G2=rawget(_G,'ProjectWZMGfx') if G2 and G2.bagOn and G2.bagHud then pcall(G2.bagTick,G2.bagHud,G2.bagX) G2.bagSeq=nil end return r end
   M.Show=G.bagShowW end
  G.bagHud=hud G.bagX=x
  -- a chest was opened: the page with it (the mobile game shows nothing for it); it goes when the chest closes
  if hud and x and l then local co=bagOv('loot_container_open')
   if co~=0 and (G.bagCo or 0)==0 then G.log[#G.log+1]='log:dmz chest open (type '..co..')' if not w then G.bagCo=co G.bagAuto=true pcall(function() LUI.primaryRoot:processEvent({name='br_togglequickinventory',down=true,controller=0}) end) pcall(function() l,w=G.bagLayer() end) end   -- the event that the inventory button sends; dmzo:c = a crate for the raid XP ([dmzop])
   elseif co==0 and (G.bagCo or 0)~=0 then G.bagSig=nil G.scan=nil if G.bagAuto and w then G.bagAuto=nil G.bagCo=0 G.bagShut('the chest') return end G.bagAuto=nil end
   G.bagCo=co end
  if not w then G.bagClose() G.bagSeq=tonumber(type(G.cfg)=='table' and G.cfg.dpad_down_seq or nil) return end
  pcall(function() w:SetAlpha(0) w:SetAnchorsAndPosition(0,0,0,0,9000*_1080p,9000*_1080p,0,0) end)
  -- the layer throws its children away when it is cleared: a page that is gone is drawn again
  if G.bagO and bagKid(l,'WZMDmzBag')==nil then G.bagClose() end
  local seq=tonumber(type(G.cfg)=='table' and G.cfg.dpad_down_seq or nil)   -- the keyboard's B opens it and closes it (nil right after Show: cfg still has the number from before the press)
  if G.bagO and seq and G.bagSeq and seq~=G.bagSeq then G.bagSeq=seq G.bagShut('the open button') return end
  G.bagSeq=seq
  local d=G.bagData() G.scanStep(d.ch)   -- [dmzop]
  if not G.bagO then   -- just opened: the gun in slot 1, or the first thing there is
   G.bagOT=d.ch and G.bagNow() or nil
   G.bagSel=nil G.bagQ=nil if d.ch then for i=0,11 do if not G.bagSel and d.ch.list[i] then G.bagSel=40+i end end end
   for i=0,11 do if not G.bagSel and d.it[i] then G.bagSel=20+i end end
   for _,i in ipairs{1,2,8,9} do if not G.bagSel and (i<3 and d.guns[i] or i>2 and d.slot[i] and d.slot[i].k>0) then G.bagSel=i end end
   G.bagSel=G.bagSel or 1 G.navFocus.bag='WZMBag'..G.bagSel
  end
  if G.bagQ then local i=table.remove(G.bagQ,1) if i and d.ch and d.ch.list[i] then if bagGun(d.ch.list[i],i) and G.bagGunRoom()<1 then G.bagGunT=G.bagNow() else G.bagTake(i,true) end end if #G.bagQ==0 then G.bagQ=nil end end
  local at=G.bagAmmoT if at then local g=d.guns[at.i] at.n=at.n+1 if not g or g.r<=0 or at.n>12 then G.bagAmmoT=nil elseif g.r<at.r then at.r=g.r G.bagCmd('drop_stock_ammo',at.i-1) end end
  if G.bagSel and G.bagSel>=40 and not (d.ch and d.ch.list[G.bagSel-40]) then local s for i=0,11 do if not s and d.ch and d.ch.list[i] then s=40+i end end G.bagSel=s or 20 G.navFocus.bag='WZMBag'..G.bagSel end
  local sg={tostring(G.bagFullT and G.bagNow()-G.bagFullT<3),tostring(G.bagGunT and G.bagNow()-G.bagGunT<4),d.p,d.pm,tostring(d.rev),tostring(d.bt),tostring(G.bagSel),tostring(G.navShown),d.ks and d.ks.m or '',d.tac and d.tac.m..d.tac.k or '',d.let and d.let.m..d.let.k or '',d.fld and d.fld.m or ''}
  for i=1,3 do local g=d.guns[i] sg[#sg+1]=g and (g.n..g.a..'/'..g.r..tostring(g.ins)) or '-' end
  for i=8,10 do local s=d.slot[i] sg[#sg+1]=s and (s.k..tostring(s.t)) or '-' end
  for i=0,11 do local s=d.it[i] sg[#sg+1]=s and (s.id..'x'..s.q) or '-' end
  if d.ch then for i=0,11 do local s=d.ch.list[i] sg[#sg+1]=s and (s.id..'x'..s.q) or '-' end sg[#sg+1]=tostring(G.scan and G.scan.cur)..':'..(G.scanLeft(d.ch)) end
  local sig=table.concat(sg,'|')
  G.bagD=d
  if sig~=G.bagSig and not (G.bagO and G.tdHeld()) then if not G.bagO then G.log[#G.log+1]='log:dmz backpack open' end G.bagDraw(l,d) G.bagSig=sig end
  local se=G.scanE if se and G.scan then pcall(function() se.e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,se.x*_1080p,(se.x+se.w*(G.scan.f or 0))*_1080p,se.y*_1080p,(se.y+se.h)*_1080p) end) end   -- [dmzop] the search bar
  local t=tonumber(x.t) or -1
  local s=t>=0 and ('EXTRACTING IN '..math.max(0,10-t)) or ('EXFIL  '..math.floor((tonumber(x.d) or 0)/39.37+0.5)..' M')
  local hp='HEALTH  '..math.floor(tonumber(bagVal(function() return DataSources.inGame.player.health end)) or 0)..' / '..math.floor(tonumber(bagVal(function() return DataSources.inGame.player.maxHealth end)) or 100)
  local e=G.bagE if e and e.xs~=s then e.xs=s e.x:setText(s) end if e and e.hs~=hp then e.hs=hp e.hp:setText(hp) end
 end
 -- the controller on the page: d-pad / stick select, A drop (some), X drop all, B close
 function G.bagNav(k)
  G.navShown=true
  if k=='B' or k=='S' then G.bagShut('the controller') return end
  -- the button that opened the chest is still held when the page comes up: it would take everything at once
  if (k=='A' or k=='X' or k=='Y') and G.bagOT and G.bagNow()-G.bagOT<0.6 then G.bagOT=math.max(G.bagOT,G.bagNow()-0.3) return end
  if k=='A' or k=='X' or k=='Y' then G.bagAct(k) return end
  if k=='L' or k=='R' or k=='l' or k=='r' or k=='T' then return end
  return true
 end
 end
 -- [guesthud] (2026-12-19) a guest of a lobby (any device) had no ammo number and an empty plate bar for the whole match: its
 -- HUD is built after the values came in, and these two widgets only draw on a change. Once the guest stands there with a
 -- gun the HUD is built again (the ammo number is there then), and a plate bar without width gets the width it should have.
 function G.guestHud()
  G.ghC=((G.ghC or 0)+1)%5 if G.ghC~=0 then return end   -- about once a second
  local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end)
  local me if ig and G.lobbyScan then me=select(2,G.lobbyScan()) end   -- in a match the list holds only yourself: place 0 = host or alone
  if not me or (tonumber(me.idx) or 0)==0 then G.ghN=nil G.ghOk=nil G.ghTry=nil G.ghE=nil G.ghR=nil return end
  if G.topName~=nil then G.ghN=0 return end
  local P=DataSources.inGame.player
  local function v(f) local ok,r=pcall(function() return f():GetValue(0) end) return ok and r or nil end
  local gun=v(function() return (P.weapons[1] or P.weapons['1']).baseWeapon end)
  if (tonumber(v(function() return P.health end)) or 0)<=0 or type(gun)~='string' or gun=='' or gun:find('gunless',1,true) then G.ghN=0 return end
  G.ghN=(G.ghN or 0)+1
  local hm pcall(function() hm=LUI.HudManager.GetInstance() end) if not hm then return end
  if not G.ghOk and G.ghN>=3 and (G.ghTry or 0)<10 then G.ghTry=(G.ghTry or 0)+1
   local ok,e=pcall(function() hm:CloseHud() hm:CreateHud() end) G.ghOk=ok G.ghE=nil
   if ok or G.ghTry==1 or G.ghTry==10 then G.log[#G.log+1]='log:guest hud: built again'..(ok and '' or (' failed: '..tostring(e))) end
   return
  end
  local r=tonumber(v(function() return P.armorHealthRatio end)) or 0 if not G.ghOk or r<=0.01 then return end
  local root=hm.activeHud or hm.activeHUD or hm
  if G.ghR~=root or not G.ghE then G.ghR=root
   local function f(e,id,d) if d>8 then return end if tostring(e.id)==id then return e end local c=e:getFirstChild() while c do local q=f(c,id,d+1) if q then return q end c=c:getNextSibling() end end
   pcall(function() G.ghE=f(root,'ArmorFull',0) end) if not G.ghE then return end
  end
  local ok,x1,_,x2=pcall(G.ghE.getRect,G.ghE)
  if not ok then G.ghE=nil elseif type(x1)=='number' and type(x2)=='number' and x2-x1<1 then pcall(G.ghE.SetRightAnchor,G.ghE,1-math.min(1,r)) if not G.ghL then G.ghL=true G.log[#G.log+1]='log:guest hud: plate bar filled' end end
 end
 -- [dmzmap] BR.IsSquadEliminated (BRUtils.lua:619) compares the squad's count, which DMZ does not have: every minimap tap
 -- ended there with an error (ScoreboardLayer.lua:694) and the big map never opened. No count = not eliminated.
 function G.sqGuard()
  local B=rawget(_G,'BR') if type(B)~='table' or G.sqFor==B.IsSquadEliminated or type(B.IsSquadEliminated)~='function' then return end
  local orig=B.IsSquadEliminated
  B.IsSquadEliminated=function(...) local ok,v=pcall(orig,...) if ok then return v end return false end
  G.sqFor=B.IsSquadEliminated G.log[#G.log+1]='log:squad check guarded (map in DMZ)'
 end
 -- [hudfree] (2026-12-25) SPECTATE after the squad is out wiped the whole display on phones: "Failed to allocate from LUI pool". The game
 -- has room for 5,650 UI elements and the touch HUD takes about 2,400. HudManager.CreateHud closes the old HUD and builds the new one at
 -- once; the old elements come back only when the scripts' memory is collected, and not while anything still points at the old HUD.
 -- G.voxHud did in every match, also while the squad-out summary was up, so both HUDs counted. Now all our references go with the old HUD,
 -- and it is collected before the new one is built. A new variable that keeps a HUD or a widget of it belongs in here.
 function G.hudFree()
  G.voxHud,G.voxW,G.voxOff=nil,nil,nil
  G.exfilHud,G.exfilE,G.exfilS,G.gearE,G.gearS=nil,nil,nil,nil,nil
  G.dmzStatusHud,G.dmzStatus,G.bagHud,G.ghR,G.ghE=nil,nil,nil,nil,nil
  local T=rawget(_G,'__wzmTorchS') if type(T)=='table' then T.hud,T.m,T.d=nil,nil,nil end   -- [rain] the torch mask
  local a=collectgarbage('count') collectgarbage('collect')
  G.hudFreeN=(G.hudFreeN or 0)+1
  if G.hudFreeN<=20 then G.log[#G.log+1]=string.format('log:in-match hud: the old one is gone, %d KB back',a-collectgarbage('count')) end
 end
 function G.hudTick(cfg)
  pcall(G.sqGuard)
  local want=not (type(cfg)=='table' and cfg.hud_style=='mobile')
  local HM=LUI.HudManager; if not HM or not HM.CreateHud then return end
  if not rawget(HM,'_wzmClose') and type(HM.CloseHud)=='function' then   -- [hudfree]
   local close=HM.CloseHud;rawset(HM,'_wzmClose',close)
   HM.CloseHud=function(self,...)
    local had=self~=nil and self.hud and true or false   -- (the instance is userdata, not a table)
    close(self,...)
    local G2=rawget(_G,'ProjectWZMGfx') if had and G2 and G2.hudFree then pcall(G2.hudFree) end
   end
  end
  if not rawget(HM,'_wzmCreate') then
   local orig=HM.CreateHud;rawset(HM,'_wzmCreate',orig)
   HM.CreateHud=function(...)
    local G2=rawget(_G,'ProjectWZMGfx')
    if not (G2 and G2.hudConsole) or not CONDITIONS or not CONDITIONS.IsTouchEnabled then return orig(...) end
    local t=CONDITIONS.IsTouchEnabled;CONDITIONS.IsTouchEnabled=function() return false end
    local r={pcall(orig,...)};CONDITIONS.IsTouchEnabled=t
    if not r[1] then   -- no console HUD for this mode (e.g. BR: LUI.BRHUD missing): the touch HUD instead
     -- (2026-12-13) but "currentWeapon" nil (HUD.lua:85) only means the player is not in yet (a guest joining a host's
     -- match got there every time): the touch HUD for now, and hudTick tries the console HUD again (G.hudSoon)
     if tostring(r[2]):find('currentWeapon',1,true) then G2.hudSoon=tostring(r[2]) else G2.hudNoConsole=tostring(r[2]) end
     return orig(...)
    end
    return select(2,unpack(r))
   end
  end
  G.hudConsole=want
  local inGame=false;pcall(function() inGame=CONDITIONS.InGame() and true or false end)
  if not inGame then G.hudBuilt=nil;G.hudSoonN=nil;return end
  if want then pcall(function() local hm=HM.GetInstance() local r=hm and (hm.activeHud or hm.activeHUD) if r and tostring(r.id)=='MobileVirtualGamepad' then if G.brHudLayout(r) and not G.brLayoutLogged then G.brLayoutLogged=true;G.log[#G.log+1]='log:in-match hud: BR console layout applied' end end end) end
  -- rebuild once per match (and when the setting changes): the match built its HUD before this ran
  -- (only once the player is in: during loadout selection the console HUD fails, HUD.lua "currentWeapon" nil; wait for
  -- no menu on top for about a second)
  if G.topName~=nil then G.hudCalm=0 return end
  G.hudCalm=(G.hudCalm or 0)+1
  if G.hudCalm<5 then return end
  local hm;pcall(function() hm=HM.GetInstance() end)
  -- [hudtouch] (2026-12-14) the touch HUD (hud_style mobile, the Android default) is the one the game builds itself: no
  -- rebuild unless the console HUD was used before in this session. The rebuild ran while the player was not in yet
  -- (Rebirth helicopter): CreateHud failed (HUD.lua:85 "currentWeapon" nil) 21 times within 5 s, hudTick gave up with
  -- the HUD closed, and the player had no HUD and a black screen after the drop (Galaxy S21 FE without a controller).
  if want then G.hudWasConsole=true elseif hm and not G.hudWasConsole and G.hudBuilt==nil then G.hudBuilt=tostring(want)..tostring(hm) end
  if G.hudNoConsole then G.log[#G.log+1]='log:in-match hud: no console HUD here, touch HUD kept ('..G.hudNoConsole..')';G.hudNoConsole=nil;G.hudBuilt=tostring(want)..tostring(hm or '') end
  if hm and G.hudBuilt~=tostring(want)..tostring(hm) then
   G.hudSoon=nil
   local ok,err=pcall(function() hm:CloseHud();hm:CreateHud() end)
   if ok and G.hudSoon then   -- touch HUD for now: try again about once a second until the player is in (up to ~2 min)
    G.hudSoon=nil G.hudCalm=0 G.hudSoonN=(G.hudSoonN or 0)+1
    if G.hudSoonN==1 then G.log[#G.log+1]='log:in-match hud: player not in yet, console HUD again in a moment' end
    if G.hudSoonN<120 then return end
   end
   if ok then G.hudBuilt=tostring(want)..tostring(hm)
   else G.hudFails=(G.hudFails or 0)+1;if G.hudFails>20 then G.hudBuilt=tostring(want)..tostring(hm) end end
   if ok or G.hudFails==1 or G.hudFails==21 then G.log[#G.log+1]='log:in-match hud '..(want and 'console' or 'touch')..(ok and '' or (' failed: '..tostring(err))) end
  end
 end
 -- PC-style Gunsmith ([game] menu_style=pc): the mobile Gunsmith (MobileGunsmithTabsMenu, ATTACHMENTS tab) and its
 -- attachment picker (MobileAttachmentSelect) keep running underneath for the 3D weapon, the stats and the equip logic;
 -- their touch widgets are hidden and a PC-like list is drawn instead: the attachment slots as a column on the left
 -- (category + equipped attachment), the picker as a scrolling list on the right. Everything works with the d-pad
 -- (A select / equip, B back, X remove all, Y stats, RB appearance) and with the mouse. The game's own console Gunsmith
 -- can't be used: it needs the console frontend's weapon scene (progress-2026-11-30-console-menus.md).
 do
  local ACC,DRK,PNL,GRY,WHT=15000660,723466,1579290,10066329,16777215
  local function F() return FONTS.GetFont(FONTS.PrimaryBold.File) end
  local function R(p,x,y,w,h,c,a) local e=LUI.UIImage.new();e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p);e:SetRGBFromInt(c);e:SetAlpha(a or 1);p:addElement(e);return e end
  local function T(p,v,x,y,w,h,s,left,c) local e=LUI.UIText.new();e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p);e:SetFont(F());e:SetFontSize(s*_1080p);e:SetAlignment(left and LUI.Alignment.Left or LUI.Alignment.Center);e:setText(v);if c then e:SetRGBFromInt(c) end;p:addElement(e);return e end
  local function H(p,id,x,y,w,h,act) local e=LUI.UIButton.new();e.id=id;e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
   e:registerEventHandler('button_action',function()act();return true end);e:registerEventHandler('button_action_disable',function()act();return true end)
   p:addElement(e);G.navAdd(p,id,x,y,w,h,act);return e end
  local function find(e,id,d) d=d or 0 if not e or d>14 then return nil end if tostring(e.id)==id then return e end local c=e:getFirstChild() while c do local r=find(c,id,d+1) if r then return r end c=c:getNextSibling() end end
  local function txt(e) if not e then return '' end local ok,v=pcall(function() return e:getText() end) v=ok and v or '' v=tostring(v or '') if v:find('xhash',1,true) or v:sub(1,1)=='@' then return '' end return v end
  local function press(w) if w then pcall(function() w:processEvent({name='button_action',controller=0,target=w}) end) end end
  local function hide(w)
   if not w then return end
   G.nfHide(w,'gs')
   if not w._wzmGsHid then w._wzmGsHid=true
    for _,f in ipairs({'SetHandleMouseTree','SetHandleTouchTree','SetHandleMouse'}) do if w[f] then pcall(w[f],w,false) end end
    if w.SetFocusable then pcall(w.SetFocusable,w,false) end
   end
  end
  local function unhide(w)
   if not w or not w._wzmGsHid then return end
   w._wzmGsHid=nil;if w._wzmPin=='gs' then G.nfUnpin(w,'gs',1) else pcall(w.SetAlpha,w,1) end
   for _,f in ipairs({'SetHandleMouseTree','SetHandleTouchTree','SetHandleMouse'}) do if w[f] then pcall(w[f],w,true) end end
  end
  -- a tap at an element's centre through the runtime (the game's tabs only take touch)
  local function tap(e)
   local ok,x1,y1,x2,y2=pcall(function() return e:getRect() end)
   local rok,_,_,RW,RH=pcall(function() return LUI.primaryRoot:getRect() end)
   if ok and rok and x1 and RW and RW>0 then G.pending[#G.pending+1]=string.format('set:pad_touch=tap,%.4f,%.4f',(x1+x2)/2/RW,(y1+y2)/2/RH) end
  end
  local function setT(e,v) if e and e._wzmT~=v then e._wzmT=v;pcall(function() e:setText(v) end) end end
  local function setC(e,c) if e and e._wzmC~=c then e._wzmC=c;pcall(function() e:SetRGBFromInt(c) end) end end
  local function loc(n) local ok,s=pcall(LocalizeString,n) s=ok and tostring(s or '') or '' if s=='' or s:find('xhash',1,true) then return '?' end return s end
  local function IMG(p,x,y,w,h) local e=LUI.UIImage.new();e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p);e:SetAlpha(0);p:addElement(e);return e end
  local function setI(e,mat)
   if not e or e._wzmImg==mat then return end
   e._wzmImg=mat
   local ok=type(mat)=='string' and mat~='' and mat~='ui_shared_transparent' and pcall(function() e:setImage(RegisterMaterial(mat)) end)
   pcall(e.SetAlpha,e,ok and 1 or 0)
  end
  -- attachment icons of the weapon on the Gunsmith (the menu's scopedData.attachmentData): category -> NAME -> icon
  local function gsIcons(menu)
   local r={}
   pcall(function()
    for _,m in ipairs(LUI.FlowManager.GetFlowManager(LUI.primaryRoot).menuInfoStack or {}) do
     if m.menu==menu and type(m.scopedData)=='table' then
      local sd=m.scopedData
      local w=sd.attachmentData[tostring(sd.currentWeaponRef)..'_mp']
      local refs={} r._refs=refs r._lo=sd.loadoutIndex r._slot=sd.weaponSlot
      for cat,list in pairs(w and w.attachments or {}) do
       local t={} r[cat]=t
       for _,a in ipairs(list) do local nm=G['gsName_'..tostring(a.ref)] or loc(a.name) G['gsName_'..tostring(a.ref)]=nm t[string.upper(nm)]=a.image
        refs[tostring(a.ref)]={cat=cat,name=string.upper(nm),image=a.image} end
      end
     end
    end
   end)
   return r
  end
  function G.gsClose() local o=G.gsRoot;G.gsRoot=nil;G.gsFor=nil;G.gsKind=nil;G.gsEquip=nil;if o then pcall(function() o:RemoveFromParent() end) end end
  -- the Gunsmith's own header: a bar with the title and two tabs, ATTACHMENTS (the slot page) and CUSTOMIZE (camos), like
  -- the main menu's tab bar (tap a tab, or LB / RB). The game's title and back arrow underneath are hidden.
  local GSTABS={'ATTACHMENTS','CUSTOMIZE','BLUEPRINTS'}
  local function gsTitle(menu)
   local ref,nm
   pcall(function() for _,m in ipairs(LUI.FlowManager.GetFlowManager(LUI.primaryRoot).menuInfoStack or {}) do if m.menu==menu and type(m.scopedData)=='table' then ref=m.scopedData.currentWeaponRef end end end)
   if type(ref)=='string' then local ok,v=pcall(WEAPON.GetName,ref) if ok then local ok2,l=pcall(LocalizeString,v) v=(ok2 and type(l)=='string' and l~='') and l or v end v=tostring(v or '') if v~='' and not v:find('xhash',1,true) then nm=v end end
   return string.upper((nm or 'WEAPON')..'  GUNSMITH')
  end
  local function gsHideTitle(menu)
   local l={}
   local function w(e,d) if not e or d>8 then return end local ok,v=pcall(function() return e:getText() end)
    if ok and type(v)=='string' and v:upper():find('GUNSMITH',1,true) and not tostring(e.id):find('WZM',1,true) then hide(e);l[#l+1]=e end
    local c=e:getFirstChild() while c do if not tostring(c.id):find('WZM',1,true) then w(c,d+1) end c=c:getNextSibling() end end
   w(menu,0)
   local b=find(menu,'MobileBackButton',4) if b then hide(b);l[#l+1]=b end
   -- the whole title bar of the menu (back arrow + title), a direct child of the menu
   local c=menu:getFirstChild() while c do if tostring(c.id)=='MenuTitle' then hide(c);l[#l+1]=c end c=c:getNextSibling() end
   G.gsTitleEls=l
  end
  -- the game's own APPEARANCE page needs its title and back arrow again
  local function gsShowTitle() for _,e in ipairs(G.gsTitleEls or {}) do unhide(e) end G.gsTitleEls=nil end
  local function gsHeader(o,menu,cur)
   local d=G.gsBare==menu and 1 or 0 local t={} for i=1+d,#GSTABS do local k=i t[#t+1]={GSTABS[i],i~=cur and function() G.gsSetTab(({'att','cust','bp'})[k]) end or nil} end   -- [ui2] (no ATTACHMENTS tab for a knife)
   G.ubar(o,(gsTitle(menu):gsub('%s+GUNSMITH$','')),function() G.uiBack() end,t,cur-d)
   gsHideTitle(menu)
  end
  function G.gsSetTab(t)
   if G.gsTab==t or (t=='att' and G.gsBare and G.gsBare==G.gsFor) then return end
   G.gsTab=t;G.gsTabSet=true
   local m=G.gsFor G.gsClose() if m then G.gsFor=nil end
  end
  -- CUSTOMIZE: the weapon's camos in our own lists (categories on the left, the category's camos on the right), from the
  -- same data the game's camo pages use (WEAPON.GetCamoDefsForWeaponChallenge: WEAPON MASTERY = the weapon's own and the
  -- completionist camos, then every camo category). A / tap equips through WEAPON.SetEquippedCamo on the loadout's weapon
  -- (what the game's SELECT CAMO does; the equipment store saves it) and the 3D weapon shows it at once. X removes the
  -- camo, Y opens the game's own APPEARANCE page (stickers, charms, gun screens).
  local function gsCamoData(menu)
   local sd
   pcall(function() for _,m in ipairs(LUI.FlowManager.GetFlowManager(LUI.primaryRoot).menuInfoStack or {}) do if m.menu==menu and type(m.scopedData)=='table' then sd=m.scopedData end end end)
   if not sd or type(sd.currentWeaponRef)~='string' then return nil end
   local w=sd.currentWeaponRef
   local ok,d=pcall(WEAPON.GetCamoDefsForWeaponChallenge,0,w)
   if not ok or type(d)~='table' then return nil end
   local cats={}
   local function add(name,list) if type(list)=='table' and #list>0 then cats[#cats+1]={name=name,list=list} end end
   local wn=gsTitle(menu):gsub('%s+GUNSMITH$','')
   add(wn..' CAMOS',d.uniqueTable);add('COMPLETIONIST',d.completionistTable)
   -- the categories' display names, as the game's CAMO CATEGORIES page builds them
   local names={}
   local ok3,all=pcall(GUNSMITH.GetAllCamoCategoriesData,d.categoryTable,d.camoTable,d.unlockedCategoryTable,d.unlockedCamoTable)
   if ok3 and type(all)=='table' then for _,e in ipairs(all) do if type(e)=='table' and type(e.ref)=='string' then
    local ok4,l=pcall(LocalizeString,e.name) if ok4 and type(l)=='string' and l~='' and not l:find('xhash',1,true) and l:sub(1,1)~='@' then names[e.ref]=l end end end end
   for _,c in ipairs(d.categoryTable or {}) do
    local ref,nm
    for _,v in pairs(c) do if type(v)=='string' and type(d.camoTable)=='table' and d.camoTable[v] then ref=v end end
    for _,v in pairs(c) do if v~=ref and type(v)~='userdata' and type(v)~='table' and type(v)~='boolean' and type(v)~='number' then
     local ok2,l=pcall(LocalizeString,v) if ok2 and type(l)=='string' and l~='' and not l:find('xhash',1,true) and l:sub(1,1)~='@' then nm=l end end end
    if ref then add(string.upper(names[ref] or nm or (ref:gsub('_',' '))),d.camoTable[ref]) end
   end
   return {w=w,lo=sd.loadoutIndex,slot=sd.weaponSlot,cats=cats}
  end
  local function gsWs(cd) local ws pcall(function() ws=LOADOUT.GetLoadoutPlayerData(0,cd.lo).weaponSetups[cd.slot] end) return ws end
  local function camoName(ref) local k='gcName_'..tostring(ref) local n=G[k] if not n then local ok,v=pcall(WEAPON.GetCamoName,ref) local ok2,l=pcall(LocalizeString,v) n=(ok and ok2 and type(l)=='string' and l~='' and not l:find('xhash',1,true)) and string.upper(l) or string.upper(tostring(ref)) G[k]=n end return n end
  local function camoImg(ref) local ok,v=pcall(WEAPON.GetCamoImage,ref) return ok and type(v)=='string' and v or nil end
  local function gcEquipped(cd) local ws=gsWs(cd) local r if ws then pcall(function() r=WEAPON.GetEquippedCamo(ws) end) end return tostring(r or 'none') end
  function G.gcEquip(ref)
   local cd=G.gcData if not cd then return end
   local ws=gsWs(cd) if not ws then return end
   local ok,err=pcall(WEAPON.SetEquippedCamo,ws,ref or 'none')
   -- the 3D weapon takes the new camo (what the game's camo grid does on focus)
   if ok and G.gsFor then pcall(GUNSMITH.PreviewCustomizationItem,G.gsFor,0,{ref=ref or 'none',gridType=12,weaponPlayerData=ws}) end
   G.log[#G.log+1]='log:pc gunsmith camo '..tostring(ref or 'none')..' on '..tostring(cd.w)..(ok and '' or (' error '..tostring(err)))
  end
  -- [ui2] (Luka 2026-12-19: "the skin and blueprint selection need an overhaul as well as the general icons as they are
  -- squished"): picture cards in rows under the gun, every picture in its own shape; the whole page is drawn again on a change.
  local KCOLS,CVIS=12,12
  local function gcClamp()
   local st=G.gc local cats=G.gcData and G.gcData.cats or {}
   st.cat=math.max(1,math.min(st.cat or 1,math.max(#cats,1)))
   if st.cat<st.ctop then st.ctop=st.cat elseif st.cat>st.ctop+CVIS-1 then st.ctop=st.cat-CVIS+1 end
   st.ctop=math.max(1,math.min(st.ctop,math.max(1,#cats-CVIS+1)))
   local L=cats[st.cat] and cats[st.cat].list or {}
   st.idx=math.max(1,math.min(st.idx or 1,math.max(#L,1)))
  end
  local gcDraw
  local function gcPickCat(i,toCamo)
   local st=G.gc local cats=G.gcData and G.gcData.cats or {}
   if not cats[i] then return end
   if st.cat~=i then st.cat=i;st.idx=1;st.top=0
    local eq=gcEquipped(G.gcData) for j,c in ipairs(cats[i].list) do if c.ref==eq then st.idx=j end end
   end
   st.col=toCamo and 'camo' or 'cat'
   gcDraw()
  end
  -- one page of cards: the frame both pages share. Returns the page.
  -- guns as picture cards in one row that scrolls sideways (weapon selection, blueprints, camos; Luka 2026-12-19 "should only be one row")
  -- list = {img,name}, st.idx = the marked card, st.top = cards left of the first one shown; sz = {cards, card width, picture width, height}
  G.CR={n=7,y=324,h=172}
  function G.cardRow(o,id,st,list,isOn,pick,redraw,sz,mark)
   local C,ut,V,Y,HH=G.UC,G.ut,sz and sz[1] or G.CR.n,G.CR.y,G.CR.h local W,PW,PH=sz and sz[2] or 254,sz and sz[3] or 240,sz and sz[4] or 120 local ST=1813/V local n=#list local maxTop=math.max(0,n-V) st.top=st.top or 0
   if st.idx-1<st.top then st.top=st.idx-1 elseif st.idx>st.top+V then st.top=st.idx-V end st.top=math.max(0,math.min(st.top,maxTop))
   for k=1,V do local i=st.top+k local it=list[i]
    if it then local x=math.floor(-904+(k-1)*ST)
     G.urect(o,x,Y,W,HH,i==st.idx and C.btn or C.card,1) if it.img then G.uimg(o,it.img,x+(W-PW)/2,Y+14,PW,PH,it.lock and 0.35 or 1) end ut(o,G.ucut(it.name,math.floor(W/9.5)),x+4,Y+HH-32,W-8,24,W<200 and 15 or #it.name>20 and 16 or 19,'c',it.lock and C.dim or C.wh)
     if isOn(it) then G.urect(o,x,Y+HH-4,W,4,C.ye,1) if W<200 then G.urect(o,x+(W-PW)/2,Y+14,PW,22,C.bg,0.85) ut(o,'EQUIPPED',x,Y+17,W,18,14,'c',C.ye) else ut(o,'EQUIPPED',x+12,Y+8,120,20,15,'l',C.ye) end end
     G.uhit(o,id..k,x,Y,W,HH,function() if st.idx==i or mark then st.idx=i pick(it) else st.idx=i redraw() end end) end end
   if maxTop>0 then local w=1808 G.urect(o,-904,Y+HH+6,w,4,C.line,1) G.urect(o,-904+w*st.top/n,Y+HH+6,w*V/n,4,C.wh,0.6)
    if st.top>0 then ut(o,'<',-956,Y+HH/2-24,48,48,40,'c',C.wh) G.uhit(o,id..'Left',-960,Y,54,HH,function() st.top=math.max(0,st.top-V) st.idx=math.min(st.idx,st.top+V) redraw() end) end
    if st.top<maxTop then ut(o,'>',908,Y+HH/2-24,48,48,40,'c',C.wh) G.uhit(o,id..'Right',906,Y,54,HH,function() st.top=math.min(maxTop,st.top+V) st.idx=math.max(st.idx,st.top+1) redraw() end) end end
   G.tsAdd(o,-904,Y,1808,HH,ST,true,function(d) local r st.top,st.idx,r=G.tsMove(st.top,st.idx,d,0,maxTop,1,n) if r~=0 then redraw() end end)
   return id..(st.idx-st.top) end
  function G.gsCards(menu,id,kind,cur,small,big,right,top)
   local old=G.gsRoot G.gsRoot=nil if old then pcall(function() old:RemoveFromParent() end) G.navItems[old]=nil end
   local C,ut=G.UC,G.ut local o=LUI.UIElement.new();o.id=id;o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
   G.navItems[o]={}
   gsHeader(o,menu,cur) top=top or 142
   R(o,-1600,top,3200,900,C.bg,0.94)
   R(o,-904,-424,640,100,C.bg,0.8) ut(o,small,-884,-414,600,26,20,'l',C.gr) ut(o,big,-884,-384,600,44,#big>24 and 26 or 36,'l',C.wh)
   if right then ut(o,right,604,top+14,300,26,20,'r',C.gr) end
   local back=find(menu,'MobileBackButton',4)
   G.gsBack=function() press(back) if not back then pcall(LUI.FlowManager.RequestLeaveMenu,menu) end end
   G.gsRoot=o;G.gsFor=menu;G.gsKind=kind
   return o
  end
  gcDraw=function()
   local menu,cd,st=G.gcMenu,G.gcData,G.gc if not menu then return end
   gcClamp()
   local C,ut=G.UC,G.ut local cats=cd and cd.cats or {} local L=cats[st.cat] and cats[st.cat].list or {} local eq=cd and gcEquipped(cd) or 'none'
   local o=G.gsCards(menu,'WZMGunsmithCust','cust',2,'EQUIPPED CAMO',eq~='none' and camoName(eq) or 'NO CAMO',#L>0 and (st.idx..' / '..#L) or '',G.CR.y-112)
   local CY=G.CR.y-60 G.uhead(o,'CAMOS   '..(cats[st.cat] and cats[st.cat].name or ''),-904,G.CR.y-98,900)
   for k,a in ipairs(G.gcActs) do G.ubtn(o,'WZMGcAct'..k,a[1],904-k*250+8,-424,242,52,false,a[3],20) end
   for k=1,CVIS do local i=st.ctop+k-1 local c=cats[i]
    if c then local x=-904+(k-1)*151 local on=i==st.cat local has=false for _,v in ipairs(c.list) do if v.ref==eq then has=true end end
     R(o,x,CY,144,46,on and C.btn or C.card,1) if on or has then R(o,x,CY+43,144,3,on and C.ye or C.dim,1) end
     ut(o,G.ucut(c.name,15),x+4,CY+12,136,22,16,'c',on and C.wh or C.gr)
     H(o,'WZMGcCat'..k,x,CY,144,46,function() gcPickCat(i,G.gc.cat==i and G.gc.col=='cat') end) end end
   local cards={} for i,v in ipairs(L) do cards[i]={ref=v.ref,name=camoName(v.ref),img=camoImg(v.ref),lock=v.isUnlocked==false} end
   local foc=G.cardRow(o,'WZMGcCamo',st,cards,function(v) return v.ref==eq end,function(v) st.col='camo' G.gcEquip(v.ref) gcDraw() end,function() gcDraw() end,{KCOLS,146,118,118},true)   -- a tap puts the camo on
   G.tsAdd(o,-904,CY,12*151,46,151,true,function(d)
    local nt=math.max(1,math.min(math.max(1,#cats-CVIS+1),st.ctop+d)) local r=nt-st.ctop if r~=0 then st.ctop=nt gcPickCat(math.max(1,math.min(#cats,st.cat+r)),false) end end)
   G.uLegend(o,'A  EQUIP      X  REMOVE CAMO      '..(G.gcActs[2] and 'Y  STICKERS & CHARMS      ' or '')..'LB / RB  TABS      B  BACK')
   if st.col=='camo' then G.navFocus.gs=foc else G.navFocus.gs='WZMGcCat'..(st.cat-st.ctop+1) end
   menu:addElement(o)
  end
  local function gsCust(menu,appearance)
   if G.gsFor==menu and G.gsKind=='cust' and G.gsRoot then return end
   G.gsClose()
   local cd=gsCamoData(menu) G.gcData=cd G.gcMenu=menu
   if G.gcFor~=menu then G.gcFor=menu;G.gc={cat=1,ctop=1,idx=1,top=0,col='cat'}
    -- start on the category of the equipped camo
    if cd then local eq=gcEquipped(cd) for i,c in ipairs(cd.cats) do for j,x in ipairs(c.list) do if x.ref==eq then G.gc.cat=i;G.gc.idx=j end end end end
   end
   G.gcActs={{'REMOVE CAMO','X',function() G.gcEquip('none');gcDraw() end},appearance and {'STICKERS & CHARMS','Y',appearance} or nil}
   gcDraw()
   G.log[#G.log+1]='log:pc gunsmith customize built ('..tostring(cd and cd.w)..', '..(cd and #cd.cats or 0)..' camo categories)'
  end
  -- moving through rows of cards: the new place, or nil at the edge
  function G.cardStep(k,i,n,cols,rows)
   local d=(k=='<' and -1) or (k=='>' and 1) or (k=='U' and -cols) or ((k=='D' or k=='W') and cols) or (k=='w' and -cols) or (k=='l' and -cols*rows) or (k=='r' and cols*rows) if not d or n<1 then return nil end
   local j=i+d if j<1 then if k=='l' then return 1 end return nil end
   if j>n then if (k=='D' or k=='W' or k=='r') and math.floor((i-1)/cols)<math.floor((n-1)/cols) then return n end return nil end return j end
  function G.gcEvent(k)
   local st=G.gc local cd=G.gcData if not st or not cd then if k=='B' and G.gsBack then G.gsBack() end return end
   local cats=cd.cats
   if k=='B' then if st.col=='camo' then st.col='cat';gcDraw() else G.gsBack() end return end
   if k=='X' then G.gcActs[1][3]() return end
   if k=='Y' then if G.gcActs[2] then G.gcActs[2][3]() end return end
   if k=='L' then G.gsSetTab('att') return end
   if k=='R' then G.gsSetTab('bp') return end
   local L=cats[st.cat] and cats[st.cat].list or {}
   if st.col=='cat' and k~='w' and k~='W' then
    if k=='A' or k=='D' then gcPickCat(st.cat,true) return end
    local d=(k=='<' and -1) or (k=='>' and 1) or 0 if d~=0 then gcPickCat(math.max(1,math.min(#cats,st.cat+d)),false) end
    return
   end
   if k=='A' then if L[st.idx] then G.gcEquip(L[st.idx].ref) end gcDraw() return end
   if k=='U' then st.col='cat';gcDraw() return elseif k=='D' then return end
   local j=G.cardStep(k,st.idx,#L,1,KCOLS)
   if j then st.idx=j;st.col='camo';gcDraw() end
  end
  -- BLUEPRINTS: the weapon's blueprints (WEAPON.allLootMods[weapon]: its variants with variantID ~= 0 that defaultLua
  -- unlocks), icon + name on the right (13 rows, scrolling), the focused one's picture and parts on the left. A / a tap on
  -- the focused row equips it the way the game's armory does (WEAPON.EquipModification with the blueprint's weapon table
  -- from WEAPON.GenerateWeaponTableFromID: weapon, lootItemID, variantID and the blueprint's attachments; the equipment
  -- store saves them), the first tap on another row only focuses it. X goes back to the plain weapon
  -- (WEAPON.EquipBaseWeapon, what our weapon picker does). The 3D weapon and the game's title show the new one at once.
  do
   local function bpList(w)
    G.bpCache=G.bpCache or {}
    if G.bpCache[w] then return G.bpCache[w] end
    if type(WEAPON.allLootMods)~='table' or next(WEAPON.allLootMods)==nil then pcall(WEAPON.PopulateLootMods) end
    local lab=rawget(_G,'ProjectWZMLocalCustomization')
    local set=lab and lab.blueprintIdSet and lab.blueprintIdSet()
    if type(set)=='table' and next(set)==nil then set=nil end
    local l={}
    for _,m in ipairs(type(WEAPON.allLootMods)=='table' and type(WEAPON.allLootMods[w])=='table' and WEAPON.allLootMods[w] or {}) do
     local wd=type(m)=='table' and type(m.weaponData)=='table' and m.weaponData
     local id=wd and tonumber(wd.lootID)
     local v=wd and type(m.variantData)=='table' and tonumber(m.variantData.variantID) or 0
     if id and v~=0 and ((set and set[id]) or (not set and wd.isAvailableforProject)) then
      local ref=LOOT.GetItemRefFromID(id)
      local ok,n=pcall(WEAPON.GetLootWeaponName,0,id)
      n=(ok and type(n)=='string' and n~='' and not n:find('xhash',1,true) and n:sub(1,1)~='@') and string.upper(n) or string.upper(tostring(ref))
      if lab and lab.hiddenBlueprints and lab.hiddenBlueprints[id] and n:find('_V%d+$') then n='UNNAMED BLUEPRINT' end   -- [hiddenops]
      local ok2,img=pcall(WEAPON.GetLootVariantImageByID,id)
      if not ok2 or type(img)~='string' or img=='' or img:find('xhash',1,true) or img:sub(1,1)=='@' then img=nil end
      local parts=0 if type(m.variantData.attachments)=='table' then for _ in pairs(m.variantData.attachments) do parts=parts+1 end end
      l[#l+1]={id=id,v=v,ref=ref,name=n,img=img,parts=parts}
     end
    end
    table.sort(l,function(a,b) if a.name~=b.name then return a.name<b.name end return a.id<b.id end)
    if #l>0 then G.bpCache[w]=l end
    return l
   end
   local function bpEquipped(d) local ws=gsWs(d) local id if ws then pcall(function() id=tonumber(ws.lootItemID:get()) end) end return id end
   local bpDraw
   bpDraw=function()
    local menu,d,st=G.bpMenu,G.bpData,G.bp if not menu then return end
    local C,ut=G.UC,G.ut local L=d and d.list or {} local eq=d and bpEquipped(d)
    st.idx=math.max(1,math.min(st.idx or 1,math.max(#L,1)))
    local f=L[st.idx] local en for _,v in ipairs(L) do if v.id==eq then en=v.name end end
    local o=G.gsCards(menu,'WZMGunsmithBp','bp',3,f and ((f.id==eq and 'EQUIPPED' or 'BLUEPRINT')..'   |   '..(f.parts==1 and '1 ATTACHMENT' or f.parts..' ATTACHMENTS')) or 'BLUEPRINT',f and f.name or 'NONE FOR THIS WEAPON',#L>0 and (st.idx..' / '..#L) or '',G.CR.y-56)
    G.uhead(o,'BLUEPRINTS',-904,G.CR.y-42,300) ut(o,'EQUIPPED:  '..(en or 'NONE'),-604,G.CR.y-40,900,24,19,'l',C.gr)
    if f and f.id~=eq then G.ubtn(o,'WZMBpEquip','EQUIP',662,-424,242,52,true,function() G.bpEquip(f);bpDraw() end,22) end
    if en then G.ubtn(o,'WZMBpAct1','NO BLUEPRINT',412,-424,242,52,false,G.bpActs[1][3],20) end
    local foc=G.cardRow(o,'WZMBpRow',st,L,function(v) return v.id==eq end,function(v) G.bpEquip(v) bpDraw() end,function() bpDraw() end)
    G.uLegend(o,'A  EQUIP      X  NO BLUEPRINT      LT / RT  PAGE      LB / RB  TABS      B  BACK')
    G.navFocus.gs=foc
    menu:addElement(o)
   end
   function G.bpEquip(it)
    local d=G.bpData if not d then return end
    local ws=gsWs(d) if not ws then return end
    local ok,err
    if it then ok,err=pcall(function()
      local wt=WEAPON.GenerateWeaponTableFromID(0,it.id)
      if type(wt)~='table' then error('no weapon table for '..tostring(it.id)) end
      return WEAPON.EquipModification(ws,wt,0) end)
    else ok,err=pcall(WEAPON.EquipBaseWeapon,ws,d.w) end
    if ok and G.gsFor then
     local camo='none' pcall(function() camo=WEAPON.GetEquippedCamo(ws) or 'none' end)
     -- the 3D weapon (built from the loadout's weapon setup, like the camo preview)
     pcall(GUNSMITH.PreviewCustomizationItem,G.gsFor,0,{ref=camo,gridType=12,weaponPlayerData=ws})
     -- the game's weapon title (shown on ATTACHMENTS) still names the old one: blueprint name + blueprint mark
     local ti=find(G.gsFor,'ItemTitleIcon',6)
     if ti then
      local t=find(ti,'Title',1) if t then pcall(function() t:setText(it and it.name or (gsTitle(G.gsFor):gsub('%s+GUNSMITH$',''))) end) end
      local ic=find(ti,'Icon',1) if ic then pcall(ic.SetAlpha,ic,it and 1 or 0) end
     end
    end
    G.log[#G.log+1]='log:pc gunsmith blueprint '..(it and (tostring(it.ref)..' ('..tostring(it.id)..')') or 'none')..' on '..tostring(d.w)..(ok and '' or (' error '..tostring(err)))
   end
   function G.gsBp(menu)
    if G.gsFor==menu and G.gsKind=='bp' and G.gsRoot then return end
    G.gsClose()
    local sd
    pcall(function() for _,m in ipairs(LUI.FlowManager.GetFlowManager(LUI.primaryRoot).menuInfoStack or {}) do if m.menu==menu and type(m.scopedData)=='table' then sd=m.scopedData end end end)
    local d
    if sd and type(sd.currentWeaponRef)=='string' then d={w=sd.currentWeaponRef,lo=sd.loadoutIndex,slot=sd.weaponSlot} d.list=bpList(d.w) end
    G.bpData=d G.bpMenu=menu
    if G.bpFor~=menu then G.bpFor=menu;G.bp={idx=1,top=0}
     if d then local eq=bpEquipped(d) for i,v in ipairs(d.list) do if v.id==eq then G.bp.idx=i end end end   -- start on the equipped blueprint
    end
    G.bpActs={{'NO BLUEPRINT','X',function() G.bpEquip(nil);bpDraw() end}}
    bpDraw()
    G.log[#G.log+1]='log:pc gunsmith blueprints built ('..tostring(d and d.w)..', '..(d and #d.list or 0)..' blueprints)'
   end
   function G.bpEvent(k)
    local st=G.bp local d=G.bpData
    if k=='B' then if G.gsBack then G.gsBack() end return end
    if k=='L' then G.gsSetTab('cust') return end
    if k=='R' or not st or not d then return end
    if k=='X' then G.bpActs[1][3]() return end
    local L=d.list
    if k=='A' then if L[st.idx] then G.bpEquip(L[st.idx]) end bpDraw() return end
    local j=G.cardStep(k,st.idx,#L,1,G.CR.n) if j then st.idx=j;bpDraw() end
   end
  end
  -- the slot page
  local function gsMain(menu)
   local mg=find(menu,'MobileGunsmith',4)
   local slots={}
   if mg then for i=1,14 do local b=find(mg,'GLGunsmithButton'..i,1) if b then slots[#slots+1]={i=i,b=b} end end end
   -- a weapon without attachments (melee, some launchers): its CUSTOMIZE and BLUEPRINTS in the same look, without the ATTACHMENTS tab
   if #slots>0 then G.gsHad=menu elseif G.gsHad~=menu then
    if G.gsNoFor~=menu then G.gsNoFor=menu;G.gsNo=0 end G.gsNo=G.gsNo+1
    local ref pcall(function() for _,m in ipairs(LUI.FlowManager.GetFlowManager(LUI.primaryRoot).menuInfoStack or {}) do if m.menu==menu then ref=m.scopedData.currentWeaponRef end end end)
    if type(ref)=='string' and (ref:find('_me_',1,true) or G.gsNo>40) then
     for _,n in ipairs({'CustomizeGrid','CustomizationStateGrid'}) do hide(find(menu,n,4)) end
     hide(menu.MobileSidebar);hide(menu.Tabs);hide(menu.Header);hide(find(menu,'ItemDetailsContainer',3))
     if G.gsBare~=menu then G.gsBare=menu;G.gsTabFor=menu;G.gsTab='cust' end if G.gsTab=='att' then G.gsTab='cust' end G.gsTabSet=nil
     if G.gsTab=='bp' then G.gsBp(menu) else gsCust(menu,nil) end return end
   end
   if #slots==0 then G.gsClose();gsShowTitle();unhide(menu.Tabs);unhide(menu.MobileSidebar);hide(menu.Header) return end   -- APPEARANCE tab (or still building): the game's own page
   if G.gsHold and G.gsHold>0 then G.gsHold=G.gsHold-1 return end   -- switching to APPEARANCE
   for _,s in ipairs(slots) do hide(s.b) end
   hide(menu.MobileSidebar);hide(menu.Tabs);hide(menu.Header)   -- Header: CP, social, inbox, settings, sub-nav icons
   -- a new Gunsmith starts on ATTACHMENTS
   if G.gsTabFor~=menu then G.gsTabFor=menu;if not G.gsTabSet then G.gsTab='att' end end
   G.gsTabSet=nil
   local tab1=find(menu,'tab1',6)
   local function appearance() G.gsClose();gsShowTitle();unhide(find(menu,'ItemDetailsContainer',3));G.gsHold=15;unhide(menu.Tabs);unhide(menu.MobileSidebar) if tab1 then tap(tab1) end end
   -- the weapon's name / level block of the game shows through the CUSTOMIZE lists: hidden there
   local det=find(menu,'ItemDetailsContainer',3)
   if G.gsTab=='cust' then hide(det);gsCust(menu,appearance) return end
   if G.gsTab=='bp' then hide(det);G.gsBp(menu) return end
   hide(det)   -- [ui2] name and count stand in the bar
   if G.gsFor==menu and G.gsKind=='main' and G.gsRoot then
    local n=0 local C2=G.UC
    -- the equipped attachments from the loadout data (the hidden buttons' labels lag behind REMOVE ALL)
    local byCat
    local im=G.gsIconMap
    if im and im._refs and im._lo and im._slot then pcall(function()
     local ws=LOADOUT.GetLoadoutPlayerData(0,im._lo).weaponSetups[im._slot]
     local t={}
     for i=0,(GUNSMITH.maxMods or 5)-1 do local ref=tostring(ws.attachmentSetup[i].attachment:get()) local a=im._refs[ref] if a then t[a.cat]=a.name end end
     byCat=t
    end) end
    for k,s in ipairs(slots) do local r=G.gsRows[k] if r then
     local cat=txt(find(s.b,'CategoryName',2)) local nm=txt(find(s.b,'AttachmentName',2))
     if byCat then nm=byCat[tostring(s.b._category)] or '' end
     if nm~='' then n=n+1 end
     setT(r.cat,string.upper(cat));setT(r.name,nm~='' and G.ucut(string.upper(nm),r.n) or 'NONE');setC(r.name,nm~='' and WHT or GRY);setC(r.bar,nm~='' and ACC or 4210752)
     local ic=G.gsIconMap and G.gsIconMap[tostring(s.b._category)]
     setI(r.icon,nm~='' and ic and ic[string.upper(nm)] or nil)
    end end
    setT(G.gsModsText,'ATTACHMENTS   '..n..' / 5') for k,e in ipairs(G.gsPips or {}) do setC(e,k<=n and C2.ye or C2.line) end
    if im and im._lo and im._slot then pcall(function() local ws=LOADOUT.GetLoadoutPlayerData(0,im._lo).weaponSetups[im._slot] local wt=WEAPON.GenerateWeaponTable(ws) G.gsWT=wt G.gstShow(G.gsRoot,424,G.gunStats(wt)) end)
     pcall(function() local c=G.bcOf(LOADOUT.GetLoadoutPlayerData(0,im._lo).weaponSetups[im._slot]) G.gsCode=c setT(G.gsCodeText,G.bcErr and G.nowMs()-G.bcErr<5000 and 'WRONG CODE' or c~='' and c or 'NO CODE') setT(G.gsCodeTag,G.bcJust(c) and 'COPIED' or 'COPY') end) end
    return
   end
   G.gsClose()
   local o=LUI.UIElement.new();o.id='WZMGunsmith';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
   local back=find(menu,'MobileBackButton',4)
   G.gsRows={}
   -- [ui2] the slots stand around the gun (Luka 2026-12-19: "a more classic gunsmith that has its attachment selection around the gun"),
   -- each with a line to its part (G.gsSpot)
   local C,ut=G.UC,G.ut local top,bot={},{} local gref pcall(function() for _,m in ipairs(LUI.FlowManager.GetFlowManager(LUI.primaryRoot).menuInfoStack or {}) do if m.menu==menu and type(m.scopedData)=='table' then gref=tostring(m.scopedData.currentWeaponRef):gsub('_mp$','') end end end)
   for _,s in ipairs(slots) do s.cat=string.upper(txt(find(s.b,'CategoryName',2))) local ct=tostring(s.b._category) s.p={G.gsSpot(gref,ct)} local l=(ct=='muzzle' or ct=='frontpiece' or ct=='gunperk' or ct=='optic' or ct=='backpiece' or ct=='conversionkit' or ct=='boltassembly' or ct=='stockpad') and top or bot l[#l+1]=s end
   local function by(a,b) if a.p[1]~=b.p[1] then return a.p[1]<b.p[1] end return a.i<b.i end table.sort(top,by) table.sort(bot,by)
   while #top>#bot+2 do table.insert(bot,table.remove(top,math.ceil(#top/2))) end while #bot>#top+2 do table.insert(top,table.remove(bot,math.ceil(#bot/2))) end table.sort(top,by) table.sort(bot,by)
   local lines=LUI.UIElement.new() lines:SetAnchorsAndPosition(0,0,0,0,0,0,0,0) o:addElement(lines)
   for q,l in ipairs({top,bot}) do local n=#l local step=math.min(350,n>1 and (1808-272)/(n-1) or 350) local w=math.min(272,step-12) local y=q==1 and -380 or 200
    for j,s in ipairs(l) do local x=-w/2+(j-(n+1)/2)*step local ax,ay=s.p[1],s.p[2] local cx,ey=x+w/2,q==1 and y+92 or y
     rect(lines,cx-1,q==1 and ey or ey-24,2,24,C.gr,0.8) G.uline(lines,cx,q==1 and ey+24 or ey-24,ax,ay,C.gr) rect(lines,ax-4,ay-4,8,8,C.gr,1)
     R(o,x,y,w,92,C.card,0.94) local bar=R(o,x,y,5,92,C.line,1)
     local k=0 for i,v in ipairs(slots) do if v==s then k=i end end
     G.gsRows[k]={cat=T(o,'',x+20,y+14,w-26,24,18,true,C.gr),name=T(o,'',x+20,y+44,w-26,30,20,true,C.wh),bar=bar,n=math.floor((w-30)/11.2)}
     H(o,'WZMGsSlot'..k,x,y,w,92,function() G.navFocus.gs='WZMGsSlot'..k;G.gsMainFocus='WZMGsSlot'..k;G.gsCatName=s.cat;G.gsWName=(gsTitle(menu):gsub('%s+GUNSMITH$',''));press(s.b) end) end end
   local side=find(menu,'MobileSidebar',2)
   -- the game's own name for the button first: its text is in the player's language
   local function sideId(e,id,d) local c=e and d<5 and e:getFirstChild() or nil while c do if c._buttonId==id then return c end local r=sideId(c,id,d+1) if r then return r end c=c:getNextSibling() end end
   local function sideBtn(id,word) local b=sideId(side,id,0) if b or not side then return b end local c=side:getFirstChild() while c do if txt(find(c,'Text',2)):upper():find(word,1,true) then return c end c=c:getNextSibling() end end
   local acts={{'COPY CODE','Y',function() G.bcCopy(G.gsCode) end},{'REMOVE ALL','X',function() local b=sideBtn('RemoveAll','REMOVE ALL') if b then press(b) else G.log[#G.log+1]='log:gunsmith: no REMOVE ALL button' end end},{'CUSTOMIZE','RB',function() G.gsSetTab('cust') end}}
   G.gsActs=acts
   -- [buildcode] the build's code (a click copies it), REMOVE ALL; left of them the gun's values
   R(o,604,324,300,84,C.card,0.96) T(o,'BUILD CODE',620,334,180,24,18,true,C.gr) G.gsCodeTag=ut(o,'COPY',620,334,268,24,19,'r',C.ye) G.gsCodeText=T(o,'',620,364,280,32,25,true,C.wh) H(o,'WZMGsAct1',604,324,300,84,acts[1][3])
   R(o,604,418,300,66,C.btn,0.96) T(o,'REMOVE ALL',604,435,300,32,25,false,C.wh) H(o,'WZMGsAct2',604,418,300,66,acts[2][3])
   G.uLegend(o,'A  SELECT      X  REMOVE ALL      Y  COPY CODE      LB / RB  TABS      B  BACK')
   gsHeader(o,menu,1)
   G.gsModsText=ut(o,'',364,-512,330,30,24,'r',C.wh) G.gsPips={} for k=1,5 do G.gsPips[k]=R(o,714+(k-1)*39,-500,34,8,C.line,1) end
   G.gsBack=function() press(back) if not back then pcall(LUI.FlowManager.RequestLeaveMenu,menu) end end
   G.gsRoot=o;G.gsFor=menu;G.gsKind='main'
   G.gsIconMap=gsIcons(menu)
   G.navFocus.gs=G.gsMainFocus or 'WZMGsSlot1'
   menu:addElement(o)
   gsMain(menu)
   G.log[#G.log+1]='log:pc gunsmith built ('..#slots..' slots)'
  end
  -- the attachment picker
  local ROWS=6   -- [ui2] a row of six cards under the gun
  local function gsSel(menu)
   local g=find(menu,'AttachmentGrid',3)
   if not g then G.gsClose() return end
   local ok,md=pcall(CONTENT_GRIDS.GetMetaDataTable,g)
   local L=ok and type(md)=='table' and type(md.allAttachments)=='table' and md.allAttachments[md.category]
   if type(L)~='table' or #L==0 then return end
   hide(g);hide(find(menu,'HorizontalScrollbar',2));hide(menu.Header);hide(menu.MobileGenericHeader)   -- the top-right icons (CP, social, inbox, settings)
   local eq={} for _,r in pairs(md.equippedItemsRefs or {}) do eq[tostring(r)]=true end
   if not (G.gsFor==menu and G.gsKind=='sel' and G.gsRoot) then
    G.gsClose()
    local o=LUI.UIElement.new();o.id='WZMGunsmithSel';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
    local C,ut=G.UC,G.ut
    G.ubar(o,G.gsWName or 'WEAPON',function() G.uiBack() end,{{'ATTACHMENTS'}},1) pcall(gsHideTitle,menu) hide(find(menu,'ItemDetailsContainer',3))
    R(o,-1600,136,3200,900,C.bg,0.82)
    ut(o,string.upper(tostring(G.gsCatName or md.category)),-904,156,900,30,25,'l',C.wh) G.gsCount=ut(o,'',372,158,400,28,22,'r',C.gr)
    G.gsRows={}
    for k=1,ROWS do
     local x=-904+(k-1)*303 local y=196
     local bg=R(o,x,y,293,190,C.card,1)
     local bar=R(o,x,y+186,293,4,C.ye,0)
     local icon=IMG(o,x+56,y+50,180,90)
     local nm=T(o,'',x+16,y+14,270,28,21,true,C.wh)
     local tag=T(o,'',x+16,y+150,262,26,19,true,C.ye) local tb=T(o,'',x+16,y+150,262,26,19,true,C.rd)
     local fr={R(o,x,y,293,3,C.ye,0),R(o,x,y+187,293,3,C.ye,0),R(o,x,y,3,190,C.ye,0),R(o,x+290,y,3,190,C.ye,0)}
     G.gsRows[k]={bg=bg,bar=bar,name=nm,tag=tag,tb=tb,icon=icon,fr=fr}
     -- the first click shows it on the gun, a click on the shown one (or EQUIP) takes it
     H(o,'WZMGsRow'..k,x,y,293,190,function() local i=(G.gsTop or 1)+k-1 G.navFocus.gs='WZMGsRow'..k if G.gsIdx==i then G.gsEquipStart(i) else G.gsIdx=i if G.gsFor then pcall(gsSel,G.gsFor) end end end)
    end
    G.tsAdd(o,-904,196,1808,190,303,true,function(d)
     local L=G.gsList or {} local r
     G.gsTop,G.gsIdx,r=G.tsMove(G.gsTop or 1,G.gsIdx or 1,d,1,math.max(1,#L-ROWS+1),1,#L)
     if r~=0 then G.navFocus.gs='WZMGsRow'..(G.gsIdx-G.gsTop+1) if G.gsFor then pcall(gsSel,G.gsFor) end end end)
    local function page(d) local n=#(G.gsList or {}) G.gsTop=math.max(1,math.min(math.max(1,n-ROWS+1),(G.gsTop or 1)+d*ROWS)) G.gsIdx=math.max(G.gsTop,math.min(G.gsTop+ROWS-1,G.gsIdx or 1)) G.navFocus.gs='WZMGsRow'..(G.gsIdx-G.gsTop+1) if G.gsFor then pcall(gsSel,G.gsFor) end end
    if #L>ROWS then for k=1,2 do local x=788+(k-1)*60 R(o,x,148,56,40,C.btn,1) T(o,k==1 and '<' or '>',x,153,56,30,26,false,C.wh) H(o,'WZMGsPage'..k,x,148,56,40,function() page(k==1 and -1 or 1) end) end end
    R(o,604,412,300,66,C.ye,1) T(o,'EQUIP',604,429,300,32,26,false,723466) H(o,'WZMGsEquip',604,412,300,66,function() G.gsEquipStart(G.gsIdx or 1) end)
    G.uLegend(o,'A  EQUIP      B  BACK')
    local back=find(menu,'MobileBackButton',4)
    G.gsBack=function() press(back) if not back then pcall(LUI.FlowManager.RequestLeaveMenu,menu) end end
    G.gsRoot=o;G.gsFor=menu;G.gsKind='sel';G.gsList=L;G.gsPrevIdx=nil;G.gsPrevTries=0
    G.gsIdx=1 for i,v in ipairs(L) do if eq[tostring(v.ref)] then G.gsIdx=i end end
    G.gsTop=math.max(1,math.min(G.gsIdx-math.floor(ROWS/2),#L-ROWS+1))
    G.navFocus.gs='WZMGsRow'..(G.gsIdx-G.gsTop+1)
    menu:addElement(o)
    G.log[#G.log+1]='log:pc gunsmith picker built ('..tostring(md.category)..', '..#L..' items)'
   end
   G.gsList=L
   local top=G.gsTop or 1
   setT(G.gsCount,G.gsIdx..' / '..#L)
   local old for r in pairs(eq) do if r~='none' then old=r end end local base=G.gsWT and G.gunStats(G.gsWT) or nil   -- [gunstats]
   if base then local v=L[G.gsIdx or 1] G.gstShow(G.gsRoot,418,base,v and not eq[tostring(v.ref)] and G.gunStats(G.gstWith(G.gsWT,old,v.ref,md.category)) or nil) end
   for k=1,ROWS do local r=G.gsRows[k] local v=L[top+k-1]
    if v then
     local nm=G['gsName_'..tostring(v.ref)] or loc(v.name) G['gsName_'..tostring(v.ref)]=nm
     if v.ref=='none' then nm='NONE' end
     setT(r.name,string.upper(nm));setI(r.icon,v.ref~='none' and v.image or nil)
     local lock=(v.unlocked==false) or v.isBlocked or v.isVisuallyLocked
     local good,bad='','' if base and not eq[tostring(v.ref)] and not lock then local st=G.gunStats(G.gstWith(G.gsWT,old,v.ref,md.category)) if st then local up,dn
       for _,e in ipairs(G.GSTAT) do local d=st[e[1]]-base[e[1]] if d>0 and (not up or d>up[2]) then up={e[2],d} elseif d<0 and (not dn or d<dn[2]) then dn={e[2],d} end end good=up and up[1] or '' bad=dn and dn[1] or '' end end
     setT(r.tag,eq[tostring(v.ref)] and 'EQUIPPED' or (lock and 'LOCKED' or good)) setT(r.tb,bad) pcall(function() local w=good~='' and 16+#good*11 or 0 local x=-904+(k-1)*303+16+w r.tb:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+200)*_1080p,346*_1080p,372*_1080p) end)
     setC(r.tag,eq[tostring(v.ref)] and ACC or (lock and GRY or G.UC.gn));setC(r.name,lock and GRY or WHT)
     pcall(r.bg.SetAlpha,r.bg,1);pcall(r.bar.SetAlpha,r.bar,eq[tostring(v.ref)] and 1 or 0)
    else setT(r.name,'');setT(r.tag,'');setT(r.tb,'');setI(r.icon,nil);pcall(r.bg.SetAlpha,r.bg,0);pcall(r.bar.SetAlpha,r.bar,0) end
    for _,e in ipairs(r.fr) do pcall(e.SetAlpha,e,(v and top+k-1==G.gsIdx) and 1 or 0) end
   end
   -- preview: the focused row's attachment goes on the gun and into the game's STATS chart (gain_focus on the hidden
   -- grid item, like the touch grid's focus); retried until the grid item for that row is in (it scrolls)
   if not G.gsEquip and L[G.gsIdx or 1] and G.gsPrevIdx~=G.gsIdx then
    G.gsPrevTries=(G.gsPrevTries or 0)+1
    local col=(G.gsIdx or 1)-1
    pcall(function() g:SetTargetColumn(col,true,true) end)
    local ok2,el=pcall(function() return g:GetElementAtPosition(col,0) end)
    local v=L[G.gsIdx or 1]
    local want=string.upper(v.ref=='none' and '' or (G['gsName_'..tostring(v.ref)] or loc(v.name)))
    local got=ok2 and el and string.upper(txt(find(el,'PrimaryLabel',6))) or nil
    if el and (got==want or v.ref=='none' or G.gsPrevTries>=6) then
     G.gsPrevIdx=G.gsIdx;G.gsPrevTries=0
     pcall(function() el:processEvent({name='gain_focus',controller=0,target=el,focusType=1}) end)
    end
   end
   -- the visible rows' focus targets: only rows with an item
   local l=G.navItems[G.gsRoot] if l then for k=#l,1,-1 do local id=l[k].id local n=tonumber(id:match('WZMGsRow(%d+)')) if n and not L[top+n-1] then table.remove(l,k) end end end
   -- equip: scroll the hidden grid to the item, then the game's own button for it (by its label)
   local e=G.gsEquip
   if e then
    e.tries=e.tries+1
    local col=e.i-1
    pcall(function() g:SetTargetColumn(col,true,true) end)
    local ok2,el=pcall(function() return g:GetElementAtPosition(col,0) end)
    local want=string.upper(L[e.i] and (L[e.i].ref=='none' and '' or loc(L[e.i].name)) or '')
    local got=ok2 and el and string.upper(txt(find(el,'PrimaryLabel',6))) or nil
    if el and (got==want or (want=='' and e.i==1) or e.tries>=6) then G.gsEquip=nil;press(el)
     G.log[#G.log+1]='log:pc gunsmith equip '..tostring(L[e.i] and L[e.i].ref)..(got==want and '' or ' (label '..tostring(got)..')')
    elseif e.tries>=10 then G.gsEquip=nil end
   end
  end
  function G.gsEquipStart(i) G.gsEquip={i=i,tries=0} end
  function G.gsTick(top,name)
   if type(G.cfg)=='table' and G.cfg.menu_style=='mobile' then if G.gsRoot then G.gsClose();G.nfUnpinTag('gs') end return end
   local menu=top and top.menu
   if G.gsRoot and G.gsFor~=menu then
    local still=false
    pcall(function() for _,m in ipairs(LUI.FlowManager.GetFlowManager(LUI.primaryRoot).menuInfoStack or {}) do if m.menu==G.gsFor then still=true end end end)
    if still then return end   -- a popup over our page (remove all, ...): the game's navigation has it
    G.gsClose()
   end
   if not menu then return end
   if name=='MobileGunsmithTabsMenu' then gsMain(menu) elseif name=='MobileAttachmentSelect' then gsSel(menu) end
  end
  -- controller: our page takes it while it is on top of its menu
  local gsNavRoot=G.gsNavRootPrev or G.navRoot;G.gsNavRootPrev=gsNavRoot
  function G.navRoot()
   G.gsPopup=nil
   if G.gsRoot and G.gsFor and not (G.overlay or G.lanOverlay or G.playOverlay) then
    local fm=LUI.FlowManager.GetFlowManager(LUI.primaryRoot)
    if LUI.FlowManager.GetStackTop(fm).menu==G.gsFor then
     local s=fm.menuInfoStack local l=s and s[#s]
     if l and l.menu and l.menu~=G.gsFor then G.gsPopup=l.menu end   -- e.g. the weapon stats popup
     if G.navRingFor and G.navRingFor~=G.gsRoot then local r=G.navRingEl;G.navRingFor=nil;G.navRingEl=nil;if r then pcall(function() r:RemoveFromParent() end) end end
     return G.gsRoot,'gs'
    end
   end
   return gsNavRoot()
  end
  local gsNavEvent=G.gsNavEventPrev or G.navEvent;G.gsNavEventPrev=gsNavEvent
  function G.navEvent(k)
   local root,kind=G.navRoot()
   if kind~='gs' then return gsNavEvent(k) end
   if k=='w' then k='U' elseif k=='W' then k='D' end   -- the mouse wheel (PC)
   G.navShown=true
   if G.gsPopup then if k=='A' or k=='B' then pcall(LUI.FlowManager.RequestLeaveMenu,G.gsPopup) end return end
   if G.gsKind=='cust' then return G.gcEvent(k) end
   if G.gsKind=='bp' then return G.bpEvent(k) end
   if k=='B' then if G.gsBack then G.gsBack() end return end
   if G.gsKind=='main' then
    local a=G.gsActs or {}
    if k=='L' then return end
    if k=='Y' and a[1] then a[1][3]() return end
    if k=='X' and a[2] then a[2][3]() return end
    if k=='R' and a[3] then a[3][3]() return end
    return G.gnOursEvent(k)
   end
   -- picker: left / right through the whole list (the six cards scroll), A equips
   if k=='U' then k='<' elseif k=='D' then k='>' end
   local n=#(G.gsList or {}) if n==0 then return end
   if k=='A' then G.gsEquipStart(G.gsIdx or 1) return end
   local d=(k=='<' and -1) or (k=='>' and 1) or 0
   if d==0 then return end
   local i=math.max(1,math.min(n,(G.gsIdx or 1)+d))
   G.gsIdx=i
   local t=G.gsTop or 1
   if i<t then t=i elseif i>t+ROWS-1 then t=i-ROWS+1 end
   G.gsTop=t;G.navFocus.gs='WZMGsRow'..(i-t+1)
   if G.gsFor then pcall(gsSel,G.gsFor) end
  end
 end
 -- PC-style OPERATORS and LOADOUTS pages ([game] menu_style=pc), separate like on PC: the main menu's OPERATORS tab
 -- opens our operator page (faction tabs, operator grid with the game's portraits, the operator's skins on the right;
 -- A equips the operator, then its skins), the WEAPONS tab opens Gear Up with our LOADOUTS page on top (MULTIPLAYER /
 -- BATTLE ROYALE tabs, the 10 custom loadouts on the left, the chosen loadout's slots on the right). The slots forward to
 -- the hidden mobile Gear Up buttons, so the game's own pickers (weapons, Gunsmith, perks, equipment, field upgrades,
 -- killstreaks) edit the loadout and the equipment store saves it. The GEAR UP card keeps the mobile Gear Up (finishing
 -- moves, emblem, calling card, vehicles). Operators: OPERATOR.SetEquippedOperatorRef (groups 3/4, also written to 6/7);
 -- skins are written as their lootIndex straight into customizationSetup.operatorCustomization[op].skin (groups
 -- 3/4/6/7): OPERATOR.SetEquippedItemForLootType stores the ref string in the numeric field and breaks the skin.
 do
  local ACC,DRK,PNL,GRY,WHT=15000660,723466,1579290,10066329,16777215
  local function F() return FONTS.GetFont(FONTS.PrimaryBold.File) end
  local function pos(e,x,y,w,h) e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p) end
  local function R(p,x,y,w,h,c,a) local e=LUI.UIImage.new();pos(e,x,y,w,h);e:SetRGBFromInt(c);e:SetAlpha(a or 1);p:addElement(e);return e end
  local function T(p,v,x,y,w,h,s,left,c) local e=LUI.UIText.new();pos(e,x,y,w,h);e:SetFont(F());e:SetFontSize(s*_1080p);e:SetAlignment(left and LUI.Alignment.Left or LUI.Alignment.Center);e:setText(v or '');if c then e:SetRGBFromInt(c) end;p:addElement(e);return e end
  local function I(p,mat,x,y,w,h)
   local e=LUI.UIImage.new();pos(e,x,y,w,h)
   local ok=type(mat)=='string' and mat~='' and pcall(function() e:setImage(RegisterMaterial(mat)) end)
   if not ok then e:SetAlpha(0) end
   e._wzmImg=ok and mat or nil;p:addElement(e);return e
  end
  local function setImg(e,mat)
   if not e or e._wzmImg==mat then return end
   e._wzmImg=mat
   local ok=type(mat)=='string' and mat~='' and pcall(function() e:setImage(RegisterMaterial(mat)) end)
   pcall(e.SetAlpha,e,ok and 1 or 0)
  end
  local function H(p,root,id,x,y,w,h,act) local e=LUI.UIButton.new();e.id=id;pos(e,x,y,w,h)
   e:registerEventHandler('button_action',function()act();return true end);e:registerEventHandler('button_action_disable',function()act();return true end)
   p:addElement(e);G.navAdd(root,id,x,y,w,h,act);return e end
  local function find(e,id,d) d=d or 0 if not e or d>16 then return nil end if tostring(e.id)==id then return e end local c=e:getFirstChild() while c do local r=find(c,id,d+1) if r then return r end c=c:getNextSibling() end end
  local function clean(v) v=tostring(v or '') if v:find('xhash',1,true) or v:sub(1,1)=='@' then return '' end return v end
  local function texts(e) local t={} local function w(x,d) if not x or d>7 then return end local ok,v=pcall(function() return x:getText() end) if ok and v then v=clean(v) if v:match('%S') then t[#t+1]=(v:gsub('^%s+',''):gsub('%s+$','')) end end local c=x:getFirstChild() while c do w(c,d+1) c=c:getNextSibling() end end w(e,0) return t end
  local function press(w) if w then pcall(function() w:processEvent({name='button_action',controller=0,target=w}) end) end end
  local function hide(w,tag)
   if not w then return end
   G.nfHide(w,tag or 'lo')
   if not w._wzmLoHid then w._wzmLoHid=true
    for _,f in ipairs({'SetHandleMouseTree','SetHandleTouchTree','SetHandleMouse'}) do if w[f] then pcall(w[f],w,false) end end
    if w.SetFocusable then pcall(w.SetFocusable,w,false) end
   end
  end
  -- Gear Up's own widgets under our LOADOUTS page (also every frame from G.fsKeepHidden: Gear Up adds some later)
  function G.loHideRest(menu) local c=menu:getFirstChild() while c do if c~=G.loRoot and c~=G.pkRoot then hide(c) end c=c:getNextSibling() end end
  local function setT(e,v) v=v or '' if e and e._wzmT~=v then e._wzmT=v;pcall(function() e:setText(v) end) end end
  local function setC(e,c) if e and e._wzmC~=c then e._wzmC=c;pcall(function() e:SetRGBFromInt(c) end) end end
  local function setA(e,a) if e and e._wzmA~=a then e._wzmA=a;pcall(function() e:SetAlpha(a) end) end end
  -- a display name: localized when it is a string key, '' when it is a hash
  local function L(s)
   s=clean(s) if s=='' then return '' end
   if s:find('/',1,true) or (s:find('_',1,true) and not s:find(' ',1,true)) then local ok,v=pcall(LocalizeString,s) v=ok and clean(v) or '' if v~='' then s=v end end
   return s
  end
  local function U(s) return string.upper(s or '') end
  -- the main menu's top bar (tabs PLAY / WEAPONS / OPERATORS / BARRACKS) on the WEAPONS, OPERATORS and BARRACKS pages:
  -- the hub (and its bar) is hidden under them, so they draw the same bar with their own tab marked
  local function tabBar(o,cur)   -- [ui2]
   local key=G.pcHubSec or G.hubKey() local L={'PLAY','LOADOUTS','OPERATORS','BARRACKS'}   -- the hub's own list: G.pcTabActs belongs to it
   if key=='dmz' then L={} for i,x in ipairs(G.DMZT) do L[i]=x[2] end if cur==2 then L[2]='LOADOUTS' elseif cur==4 then cur=#L end end
   local t={} for i,n in ipairs(L) do local k=i t[i]={n,i~=cur and function() G.pcGoTab(k,cur) end or nil} end
   if key=='dmz' and cur==3 then t[3][2]=function() G.dmzTab(3) end end   -- [dmzop] CHOOSE ANOTHER OPERATOR opens this page: its own tab leads back to the slots
   G.ubar(o,key=='dmz' and 'DMZ' or key=='mp' and 'MULTIPLAYER' or 'WARZONE',nil,t,cur)
  end
  -- compare labels by their letters and digits only (the game's texts carry non-breaking spaces)
  local function K(s) return (string.upper(s or ''):gsub('[^%w]','')) end
  local function stackHas(menu) local r=false pcall(function() for _,m in ipairs(LUI.FlowManager.GetFlowManager(LUI.primaryRoot).menuInfoStack or {}) do if m.menu==menu then r=true end end end) return r end

  ------------------------------------------------------------------------------------------------ OPERATORS
  local OC,OR,SR=6,3,8          -- grid columns / rows, skin rows
  local CW,CH=176,226
  G.op=G.op or {side=0,idx=1,top=0,mode='grid',sidx=1,stop=0}
  -- [bo6safe] the BO6 operators whose file is missing or damaged (cfg.bo6_ops '|ref|ref|') are not offered; n = rows before that
  function G.opCut(t)
   local x=type(G.cfg)=='table' and tostring(G.cfg.bo6_ops or '') or '' G.opAllN=#t if x=='' then return t end
   local r={} for _,o in ipairs(t) do if not x:find('|'..tostring(o.ref)..'|',1,true) then r[#r+1]=o end end return r end
  local function opAll()
   if not G.opAllT then local ok,t=pcall(OPERATOR.GetAllOperatorsDataTable,0) if ok and type(t)=='table' and #t>0 then G.opAllT=G.opCut(t) end end
   return G.opAllT or {}
  end
  -- [section] WARZONE side: one list of every operator (side 2), no factions; equipping writes the operator into both
  -- faction slots of the Warzone stats groups 6 / 7 only (the Multiplayer ones, 3 / 4, keep their SpecGru / KorTac pair)
  local function wzSide() return G.section and G.section()=='wz' end
  local function opGroups() local sc=G.section and G.section() if sc=='wz' then return {6,7} elseif sc=='mp' then return {3,4} end return {3,4,6,7} end
  local opList
  local function opList2(side)
   if side==2 then G.opLists=G.opLists or {} if not G.opLists[2] then local l={} for s2=0,1 do for _,x in ipairs(opList(s2)) do l[#l+1]=x end end if #l>0 then G.opLists[2]=l end return l end return G.opLists[2] end
  end
  function opList(side)
   if side==2 then return opList2(2) end
   G.opLists=G.opLists or {}
   if not G.opLists[side] then local l={} for _,o in ipairs(opAll()) do if tonumber(o.superfaction)==side then l[#l+1]=o end end if #l>0 then G.opLists[side]=l end return l end
   return G.opLists[side]
  end
  local function opSkins(o)
   G.opSkinT=G.opSkinT or {}
   local s=G.opSkinT[o.ref]
   if not s then local ok,v=pcall(OPERATOR.GetSkinsTableForOperator,o) s=ok and type(v)=='table' and v or {} G.opSkinT[o.ref]=s end
   return s
  end
  local function opDefSkin(o) for _,x in ipairs(opSkins(o)) do if x.ref==o.defaultSkin then return x end end end
  -- [hiddenops] the names of the operators and skins that runtime/hidden_ops.inc adds to the game's tables (3.10 has their
  -- models, but no row, no name and no picture for them)
  G.HIDOPS={default_male_t10='SAS',default_female_t10='SHADOW COMPANY',jup_mp_shieldmaiden='UNUSED SOLDIERS'}
  G.HIDSKINS={wzm_sas_1='SAS RIFLEMAN 1',wzm_sas_2='SAS RIFLEMAN 2',wzm_sas_3='SAS CQC 1',wzm_sas_4='SAS CQC 2',
   wzm_shadow_1='SHADOW RIFLEMAN',wzm_shadow_2='SHADOW SMG',wzm_shadow_3='SHADOW GUNNER',wzm_shadow_4='SHADOW SHOTGUNNER',wzm_shadow_5='SHADOW MARKSMAN',
   wzm_soldier_1='FIRETEAM WEST',wzm_soldier_2='DEFAULT SOLDIER',wzm_soldier_3='OTTER (BODY)',wzm_soldier_4='DOMINO (BODY)',milsim_eastern_mgl_b='FS17'}
  for k,n in pairs({ghost='GHOST',price='PRICE',soap='SOAP',farah='FARAH'}) do for i=1,3 do G.HIDSKINS['wzm_voxel_'..k..'_'..i]='VOXEL '..n..' '..i end end
  local function opNames0(o) if G.HIDOPS[o.ref] then return G.HIDOPS[o.ref] end local ok,v=pcall(function() return LocalizeString(OPERATOR.GetName(o.ref)) end) return U(ok and clean(v) or '') end
  local function opName(o)
   G.opNames=G.opNames or {}
   local n=G.opNames[o.ref] or G.HIDOPS[o.ref]
   if not n then local ok,v=pcall(function() return LocalizeString(OPERATOR.GetName(o.ref)) end) n=ok and clean(v) or '' if n=='' then n=L(o.codeName) end if n=='' then n=tostring(o.ref) end n=U(n)
    -- jup_mp_india's own name is the placeholder "BLUEPRINT" (with a control character in front) and its portrait does not load (a white card): the name and
    -- picture of its default skin (Potshot) stand in for it
    if K(n)=='BLUEPRINT' then local d=opDefSkin(o) if d then local dn=U(L(d.name)) if dn~='' then n=dn end end end
    G.opNames[o.ref]=n end
   return n
  end
  local function opCardImg(o)
   if K(opNames0(o))=='BLUEPRINT' then local d=opDefSkin(o) if d and d.lootImageLg then return d.lootImageLg end end
   return o.iconLarge
  end
  local function skinName(s) G.opSkinN=G.opSkinN or {} local k=tostring(s.ref) local n=G.opSkinN[k] or G.HIDSKINS[k] if not n then n=U(L(s.name)) if n=='' then n=U(tostring(s.ref)) end G.opSkinN[k]=n end return n end
  local function eqOp(side)
   if side==2 then side=(G.side and G.side()) or 0 end   -- [section] both slots hold the same Warzone operator
   local r
   pcall(function() r=OPERATOR.GetEquippedOperatorRef(0,side) end)
   if type(r)~='string' or r=='' then pcall(function() r=PLAYER_DATA.IO(0,3).customizationSetup.operators[side]:get() end) end
   return r
  end
  local function eqSkin(o) local r pcall(function() r=OPERATOR.GetEquippedItemForLootType(0,o.ref,8) end) return r end
  local function equipOp(o)
   if wzSide() then   -- [section]
    local n=0
    for _,g in ipairs({6,7}) do if pcall(function() local c=PLAYER_DATA.IO(0,g).customizationSetup for s2=0,1 do if c.operators[s2]:get()~=o.ref then c.operators[s2]:set(o.ref) end end end) then n=n+1 end end
    G.log[#G.log+1]='log:operators: equipped '..tostring(o.ref)..' (warzone, '..n..' groups)'
    pcall(G.sideScene)
    return
   end
   local other={} if G.section and G.section()=='mp' then for _,g in ipairs({6,7}) do pcall(function() local c=PLAYER_DATA.IO(0,g).customizationSetup other[g]={c.operators[0]:get(),c.operators[1]:get()} end) end end
   local side=tonumber(o.superfaction) or 0
   -- [side] the mobile build's setter writes the operator into BOTH faction slots (one operator for everything): the
   -- other side's operator is kept, so SPECGRU and KORTAC each have their own (the main menu shows the side's one)
   local keep={} for _,g in ipairs({3,4,6,7}) do pcall(function() keep[g]=PLAYER_DATA.IO(0,g).customizationSetup.operators[1-side]:get() end) end
   local ok,err=pcall(OPERATOR.SetEquippedOperatorRef,0,side,o.ref)
   for _,g in ipairs({3,4,6,7}) do pcall(function() local c=PLAYER_DATA.IO(0,g).customizationSetup local n=c.operators[side] if n:get()~=o.ref then n:set(o.ref) end
    local k,m=keep[g],c.operators[1-side] if type(k)=='string' and k~='' and m:get()~=k then m:set(k) end end) end
   -- [section] MULTIPLAYER side: the Warzone groups keep their operator
   for g,v in pairs(other) do pcall(function() local c=PLAYER_DATA.IO(0,g).customizationSetup for s2=0,1 do if type(v[s2+1])=='string' and v[s2+1]~='' and c.operators[s2]:get()~=v[s2+1] then c.operators[s2]:set(v[s2+1]) end end end) end
   G.log[#G.log+1]='log:operators: equipped '..tostring(o.ref)..' ('..(side==0 and 'SpecGru' or 'KorTac')..')'..(ok and '' or ' error '..tostring(err))
  end
  local function equipSkin(o,s)
   if eqOp(wzSide() and 2 or (tonumber(o.superfaction) or 0))~=o.ref then equipOp(o) end
   local n=0
   for _,g in ipairs(opGroups()) do if pcall(function() PLAYER_DATA.IO(0,g).customizationSetup.operatorCustomization[o.ref].skin:set(tonumber(s.lootIndex) or s.lootIndex) end) then n=n+1 end end
   G.log[#G.log+1]='log:operators: '..tostring(o.ref)..' skin '..tostring(s.ref)..' ('..tostring(s.lootIndex)..', '..n..' groups)'
  end
  -- The page: the focused operator (or skin) stands in the middle of the main menu scene (OPERATOR.ShowPlayerCharacters
  -- with the skin's body / head models on character 0, as the main menu shows the equipped one); one row of operator
  -- cards at the bottom that scrolls left / right; the operator's skins on the right. Closing shows the equipped one again.
  local OV=8                    -- cards visible in the row
  local OCW,OCH=200,226
  local OPOSE='mgl_fe_squad_lobby_wpn_plr01'
  local function opShow(menu,head,body)
   local ok,m=pcall(OPERATOR.GetLocalPlayerCharacterModels,0,0)
   if not ok or type(m)~='table' then return end
   if head and body then m.headModel=head;m.bodyModel=body end
   pcall(OPERATOR.ShowPlayerCharacters,menu,0,{{characterModels=m,pose=OPOSE,index=0}})
  end
  -- (scrolling fast through the operators loaded a new 3D model on every step: the model is now only shown once the
  -- focus has stayed on an operator / skin for 8 ticks, G.opPrevTick from G.loTick)
  local function opPreview(op,sk)
   if not op or not sk or not sk.bodyModel or not G.opFor then return end
   local key=tostring(op.ref)..'|'..tostring(sk.ref)
   if G.opPrevKey==key then G.opPrevWant=nil return end
   if not G.opPrevWant or G.opPrevWant.key~=key then G.opPrevWant={key=key,head=sk.headModel,body=sk.bodyModel,n=0} end
  end
  function G.opPrevTick()
   local w=G.opPrevWant if not w then return end
   if not G.opRoot or not G.opFor then G.opPrevWant=nil return end
   w.n=w.n+1
   if w.n>=8 then G.opPrevWant=nil;G.opPrevKey=w.key;opShow(G.opFor,w.head,w.body) end
  end
  function G.opClose()
   local o=G.opRoot;G.opRoot=nil;G.navFocus.op=nil;if o then pcall(function() o:RemoveFromParent() end) end
   if G.pcRoot then pcall(G.pcRoot.SetAlpha,G.pcRoot,1) end
   if G.opPrevKey and G.opFor then opShow(G.opFor) end
   if G.opFor then local pw=G.opFor.PleaseWait if pw then if pw._wzmPin=='op' then G.nfUnpin(pw,'op',G.opPwA) elseif G.opPwA~=nil and not pw._wzmPin then pcall(pw.SetAlpha,pw,G.opPwA) end end end G.opPwA=nil
   G.opPrevKey=nil;G.opFor=nil;G.opPrevWant=nil
  end
  -- the page's full-screen root is a button: a tap on an empty spot of it (or where a button was a moment ago, e.g. the
  -- > arrow that goes away at the end of the row while it is tapped fast) went to the root, and LUI then ran the
  -- page's first button = the PLAY tab: the page closed by itself. The root now swallows those taps.
  local function opSwallow(o)
   o:registerEventHandler('button_action',function() return true end)
   o:registerEventHandler('button_action_disable',function() return true end)
  end
  -- [optap] touch: the first tap picks a card, the second one equips it, and nothing said so (the key legend is for a controller)
  function G.opTapHint() return G.android and not G.gnPad() end
  local function opBuild()
   local menu=G.opFor if not menu then return end
   local old=G.opRoot;G.opRoot=nil
   if old then pcall(function() old:RemoveFromParent() end) end
   local st=G.op local list=opList(st.side) local n=#list
   st.idx=math.max(1,math.min(st.idx,math.max(n,1)))
   if st.mode=='fin' and list[st.idx] then return G.opFinBuild(menu,list[st.idx]) end
   local C=G.UC local PNL,DRK,WHT,GRY=C.card,C.bg,C.wh,C.gr   -- [ui2]
   local o=LUI.UIButton.new();o.id='WZMOperators';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
   opSwallow(o)
   G.navItems[o]={}
   tabBar(o,3)
   for i,t in ipairs(st.side==2 and {} or {'SPECGRU','KORTAC'}) do
    local sel=(i-1)==st.side
    local tx=-904+(i-1)*208 R(o,tx,-424,200,54,sel and C.btn or PNL,1) G.ut(o,t,tx,-410,200,28,22,'c',sel and WHT or GRY) if sel then R(o,tx,-374,200,4,ACC,1) end
    local side=i-1
    H(o,o,'WZMOpTab'..i,tx,-424,200,54,function() if st.side~=side then st.side=side;st.idx=1;st.left=0;st.mode='grid';st.sidx=nil;opBuild() end end)
   end
   local eq=eqOp(st.side)
   local op=list[st.idx]
   -- the focused operator's name
   if op then
    -- above the row of cards, on the left
    R(o,-904,28,640,166,DRK,0.85)
    G.ut(o,opName(op),-880,44,600,56,44,'l',WHT)
    G.ut(o,U(L(op.factionRef)),-880,102,380,26,21,'l',GRY)
    local fs=st.mode=='skin' and opSkins(op)[st.sidx or 0] or nil   -- the picked skin
    if op.ref==eq and not (fs and fs.ref~=eqSkin(op) and G.opTapHint()) then G.ut(o,'EQUIPPED',-880,146,300,26,20,'l',ACC)
    elseif G.opTapHint() then G.ut(o,'TAP AGAIN TO EQUIP',-880,146,380,26,20,'l',WHT) end
    -- the operator's finishing moves (FINISHERS page)
    G.ubtn(o,'WZMOpFinBtn','FINISHERS',-484,124,200,54,false,function() G.opFinOpen() end,21)
   end
   -- skins (right)
   local sk=op and opSkins(op) or {} local cur=op and eqSkin(op)
   if op then
    if not st.sidx then st.sidx=1 for j,s in ipairs(sk) do if s.ref==cur then st.sidx=j end end end
    st.sidx=math.max(1,math.min(st.sidx,math.max(#sk,1)))
    local SC,SR=3,3 local stop=st.stop or 0 local row=math.floor((st.sidx-1)/SC)   -- picture cards
    if row<stop then stop=row elseif row>stop+SR-1 then stop=row-SR+1 end
    stop=math.max(0,math.min(stop,math.max(0,math.ceil(#sk/SC)-SR)));st.stop=stop
    R(o,430,-452,1170,646,DRK,0.9)
    G.uhead(o,'SKINS',448,-424,456,#sk>0 and (st.sidx..' / '..#sk) or '')
    for k=1,SC*SR do
     local j=stop*SC+k local s=sk[j]
     if s then
      local x,y=448+((k-1)%SC)*153,-390+math.floor((k-1)/SC)*193 local isEq=(s.ref==cur) local foc=(st.mode=='skin' and j==st.sidx) local lock=s.isUnlocked==false
      R(o,x,y,150,188,foc and C.btn or PNL,1)
      G.uimg(o,s.lootImageLg,x+6,y+6,138,138,lock and 0.35 or 1)
      local nm=skinName(s) G.ut(o,G.ucut(nm,18),x+3,y+154,144,22,15,'c',lock and C.dim or WHT)
      if isEq then R(o,x,y+184,150,4,ACC,1) R(o,x+6,y+6,80,22,DRK,0.85) G.ut(o,'EQUIPPED',x+6,y+9,80,18,14,'c',ACC) end
      local jj=j
      H(o,o,'WZMOpSkin'..k,x,y,150,188,function() if st.mode=='skin' and st.sidx==jj then equipSkin(op,sk[jj]) else st.mode='skin';st.sidx=jj end opBuild() end)
     end
    end
    if #sk==0 then T(o,'NO OTHER SKINS',448,-370,456,28,22,true,GRY) end
    G.tsAdd(o,448,-390,459,SR*193,193,false,function(d)
     local r st.stop,st.sidx,r=G.tsMove(st.stop or 0,st.sidx or 1,d,0,math.max(0,math.ceil(#sk/SC)-SR),SC,#sk) if r~=0 then opBuild() end end)
   end
   -- the row of operators (bottom)
   st.left=st.left or 0
   if st.idx-1<st.left then st.left=st.idx-1 elseif st.idx>st.left+OV then st.left=st.idx-OV end
   st.left=math.max(0,math.min(st.left,math.max(0,n-OV)))
   local rx=-OV*(OCW+12)/2+6 local ry=232
   R(o,-1600,ry-38,3200,440,DRK,0.94)
   for k=1,OV do
    local i=st.left+k local p=list[i]
    if p then
     local x=rx+(k-1)*(OCW+12)
     local isEq=(p.ref==eq) local foc=(i==st.idx)
     R(o,x,ry,OCW,OCH,foc and C.btn or PNL,1)
     I(o,opCardImg(p),x+(OCW-OCH+40)/2,ry,OCH-40,OCH-40)
     T(o,opName(p),x+4,ry+OCH-33,OCW-8,26,20,false,foc and WHT or GRY)
     if isEq then R(o,x,ry+OCH-4,OCW,4,ACC,1) G.ut(o,'EQUIPPED',x+10,ry+8,OCW-20,20,16,'l',ACC) end
     local ii=i
     H(o,o,'WZMOpCell'..k,x,ry,OCW,OCH,function() if st.mode=='grid' and st.idx==ii then equipOp(list[ii]) else st.idx=ii;st.mode='grid';st.sidx=nil;st.stop=0 end opBuild() end)
    end
   end
   -- drag the row left / right (touch scrolling)
   G.tsAdd(o,rx,ry,OV*(OCW+12),OCH,OCW+12,true,function(d)
    local nl=math.max(0,math.min(math.max(0,n-OV),st.left+d)) if nl==st.left then return end
    st.left=nl if st.idx<=st.left then st.idx=st.left+1 elseif st.idx>st.left+OV then st.idx=st.left+OV end
    st.sidx=nil;st.stop=0;opBuild() end)
   -- the arrows stay (dimmed, doing nothing) at the ends of the row: fast taps there must not land on what is under them
   H(o,o,'WZMOpLeft',-960,ry,60,OCH,function() if st.left>0 then st.left=st.left-1;if st.idx>st.left+OV then st.idx=st.left+OV end;st.sidx=nil;opBuild() end end);T(o,'<',-960,ry+OCH/2-24,60,48,44,false,st.left>0 and WHT or 4210752)
   H(o,o,'WZMOpRight',900,ry,60,OCH,function() if st.left<n-OV then st.left=st.left+1;if st.idx<=st.left then st.idx=st.left+1 end;st.sidx=nil;opBuild() end end);T(o,'>',900,ry+OCH/2-24,60,48,44,false,st.left<n-OV and WHT or 4210752)
   T(o,n>0 and (st.idx..' / '..n) or 'NO OPERATORS',-200,ry-32,400,26,18,false,GRY)
   G.uLegend(o,st.mode=='skin' and 'A  EQUIP SKIN      UP / DOWN  SKINS      Y  FINISHERS      B  OPERATORS' or (st.side==2 and 'A  EQUIP      LEFT / RIGHT  OPERATORS      UP  SKINS      Y  FINISHERS      LB / RB  TABS      B  BACK' or 'A  EQUIP      LEFT / RIGHT  OPERATORS      UP  SKINS      Y  FINISHERS      LT / RT  FACTION      LB / RB  TABS      B  BACK'))
   if st.mode=='skin' and op then G.navFocus.op='WZMOpSkin'..(st.sidx-(st.stop or 0)*3) else G.navFocus.op='WZMOpCell'..(st.idx-st.left) end
   G.opRoot=o;menu:addElement(o)
   if G.pcRoot then pcall(G.pcRoot.SetAlpha,G.pcRoot,0) end
   -- the model in the middle: the focused skin, else the operator's equipped (or first) skin
   if op then
    local s=(st.mode=='skin') and sk[st.sidx] or nil
    if not s then for _,x in ipairs(sk) do if x.ref==cur then s=x end end end
    opPreview(op,s or sk[1])
   end
  end
  function G.opOpen(menu)
   if not menu then return end
   pcall(G.playClose);pcall(G.lanClose)
   G.opFor=menu;G.opPrevKey=nil
   local st=G.op st.mode='grid';st.sidx=nil;st.left=nil
   if G.side then st.side=G.side() end   -- [side] start on the side you play
   if wzSide() then st.side=2 end   -- [section] Warzone: every operator in one list
   -- [w452] the operator table grows when the BO6 zones load (after the front end): a list read before that missed the
   -- BO6 operators, so read it again here and drop what was built from the old one
   -- [w452] (2026-12-22) the game reads its operator list once per menu Lua state, before our zones are in: the
   -- BO6 rows come with the one UI reload in G.tick (w452ui) and are picked up here
   do local ok,t=pcall(OPERATOR.GetAllOperatorsDataTable,0)
    if ok and type(t)=='table' and #t>0 and #t~=(G.opAllT and G.opAllN or 0) then G.opAllT=G.opCut(t);G.opLists=nil;G.opNames=nil;G.opSkinT=nil;G.opSkinN=nil end end
   -- start on the equipped operator of the current faction
   local eq=eqOp(st.side) for i,o in ipairs(opList(st.side)) do if o.ref==eq then st.idx=i end end
   opBuild()
   G.log[#G.log+1]='log:operators page ('..#opList(0)..' + '..#opList(1)..' operators)'
   -- [w452] diagnosis (2026-12-22, the BO6 rows were in the table (153) but not on the page): rows per superfaction value,
   -- and the fields of the rows past the 3.10 ones (index > 130)
   do local all=opAll() local h={} for _,o in ipairs(all) do local k=tostring(o.superfaction) h[k]=(h[k] or 0)+1 end
    local hs='' for k,v in pairs(h) do hs=hs..k..'='..v..' ' end
    G.log[#G.log+1]='log:operators table '..#all..' rows, superfaction '..hs
    for i=131,math.min(#all,134) do local o=all[i] G.log[#G.log+1]='log:operator row '..i..' ref='..tostring(o.ref)..' superfaction='..tostring(o.superfaction)..' faction='..tostring(o.faction)..' hidden='..tostring(o.hidden)..' locked='..tostring(o.isLocked) end end
  end
  -- [w452] tests: select tile i of the open page (negative: from the end); returns 'i/n'
  function G.opJump(i)
   local st=G.op if not (G.opFor and st) then return 'no page' end
   local n=#opList(st.side) if i<0 then i=n+1+i end
   st.idx=math.max(1,math.min(i,math.max(n,1))) opBuild()
   return st.idx..'/'..n
  end
  -- FINISHERS: the focused operator's finishing moves (executions) as a grid of cards; A / tap equips (written as the
  -- execution's lootIndex into customizationSetup.operatorCustomization[op].execution of groups 3/4/6/7, as the game's
  -- own FINISH MOVE page does; the equipment store saves it). Every finishing move is unlocked for the local profile
  -- (defaultLua.lua: loot category "executions").
  local FC,FR,FW,FH=7,3,246,180
  local function opExecs(op)
   G.opExecT=G.opExecT or {}
   local l=G.opExecT[op.ref]
   -- finishing moves without UI data (name = execution_001's "PUNCTUAL PUNCTURE", picture icon_execution_base, e.g.
   -- jup_mp_execution_dill_01, jup_mp_takedown_strawberry_*) are left out: they showed as copies with a white picture
   if not l then local ok,v=pcall(OPERATOR.GetExecutionsForOperator,op.ref,0) l={}
    for _,e in ipairs(ok and type(v)=='table' and v or {}) do if not (type(e)=='table' and e.icon=='icon_execution_base' and e.ref~='execution_001') then l[#l+1]=e end end
    if #l>0 then G.opExecT[op.ref]=l end end
   return l
  end
  local function execName(e) G.opExecN=G.opExecN or {} local k=tostring(e.ref) local n=G.opExecN[k] if not n then n=U(L(e.name)) if n=='' then n=U(tostring(e.ref)) end G.opExecN[k]=n end return n end
  local function eqExec(op) local r pcall(function() r=OPERATOR.GetEquippedExecutionDetailsByOperatorRef(0,op.ref) end) return type(r)=='table' and r.ref or nil end
  local function equipExec(op,e)
   local v=tonumber(e.lootIndex) or e.lootIndex local n=0
   for _,g in ipairs(opGroups()) do if pcall(function() PLAYER_DATA.IO(0,g).customizationSetup.operatorCustomization[op.ref].execution:set(v) end) then n=n+1 end end
   G.log[#G.log+1]='log:operators: '..tostring(op.ref)..' finisher '..tostring(e.ref)..' ('..tostring(v)..', '..n..' groups)'
  end
  function G.opFinOpen()
   local st=G.op local op=opList(st.side)[st.idx] if not op then return end
   local l=opExecs(op) local eq=eqExec(op)
   st.mode='fin';st.fi=1;st.ftop=0
   for i,e in ipairs(l) do if e.ref==eq then st.fi=i end end
   opBuild()
  end
  function G.opFinBuild(menu,op)
   local st=G.op
   local l=opExecs(op) local n=#l local eq=eqExec(op)
   st.fi=math.max(1,math.min(st.fi or 1,math.max(n,1)))
   local row=math.floor((st.fi-1)/FC)
   st.ftop=st.ftop or 0
   if row<st.ftop then st.ftop=row elseif row>st.ftop+FR-1 then st.ftop=row-FR+1 end
   local C=G.UC local PNL,DRK,WHT,GRY=C.card,C.bg,C.wh,C.gr   -- [ui2]
   local o=LUI.UIButton.new();o.id='WZMOperators';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
   opSwallow(o)
   G.navItems[o]={}
   tabBar(o,3)
   -- sub tabs: OPERATORS / FINISHERS
   for i,t in ipairs({'OPERATORS','FINISHERS'}) do
    local sel=(i==2)
    local tx=-904+(i-1)*208 R(o,tx,-424,200,54,sel and C.btn or PNL,1) G.ut(o,t,tx,-410,200,28,22,'c',sel and WHT or GRY)
    if sel then R(o,tx,-374,200,4,ACC,1)
    else H(o,o,'WZMOpFinTab1',tx,-424,200,54,function() st.mode='grid';st.sidx=nil;opBuild() end) end
   end
   local e=l[st.fi]
   R(o,-904,-350,1100,120,DRK,0.85)
   G.ut(o,opName(op),-884,-340,800,26,21,'l',GRY)
   G.ut(o,e and execName(e) or 'NO FINISHERS',-884,-310,1060,48,40,'l',WHT)
   if e then local is=e.ref==eq G.ut(o,is and 'EQUIPPED' or G.opTapHint() and 'TAP AGAIN TO EQUIP' or '',-884,-260,400,24,20,'l',is and ACC or WHT) end
   T(o,n>0 and (st.fi..' / '..n) or '',700,-250,230,26,22,false,GRY)
   if e then I(o,e.lootImage or e.image,600,-440,330,186) end
   local gx=-math.floor((FC*(FW+12)-12)/2) local gy=-200
   R(o,-1600,gy-14,3200,900,DRK,0.94)
   for r=0,FR-1 do for c=0,FC-1 do
    local i=(st.ftop+r)*FC+c+1 local x=l[i]
    if x then
     local px=gx+c*(FW+12) local py=gy+r*(FH+12)
     local isEq=(x.ref==eq) local foc=(i==st.fi)
     R(o,px,py,FW,FH,foc and C.btn or PNL,1)
     I(o,x.lootImage or x.image,px+8,py+4,FW-16,FH-44)
     T(o,execName(x),px+4,py+FH-32,FW-8,24,18,false,(x.isUnlocked==false) and GRY or WHT)
     if isEq then R(o,px,py+FH-4,FW,4,ACC,1);G.ut(o,'EQUIPPED',px+10,py+8,FW-20,20,16,'l',ACC) end
     local ii=i
     H(o,o,'WZMOpFin'..(r*FC+c+1),px,py,FW,FH,function() if st.fi==ii then equipExec(op,l[ii]) else st.fi=ii end opBuild() end)
    end
   end end
   G.tsAdd(o,gx,gy,FC*(FW+12),FR*(FH+12),FH+12,false,function(d)
    local r st.ftop,st.fi,r=G.tsMove(st.ftop,st.fi,d,0,math.max(0,math.ceil(n/FC)-FR),FC,n) if r~=0 then opBuild() end end)
   if st.ftop>0 then H(o,o,'WZMOpFinUp',880,gy-14,80,60,function() st.ftop=st.ftop-1;st.fi=math.max(1,st.fi-FC);opBuild() end);T(o,'^',880,gy-10,80,48,40,false,WHT) end
   if (st.ftop+FR)*FC<n then H(o,o,'WZMOpFinDown',880,gy+FR*(FH+12)-50,80,60,function() st.ftop=st.ftop+1;st.fi=math.min(n,st.fi+FC);opBuild() end);T(o,'v',880,gy+FR*(FH+12)-46,80,48,40,false,WHT) end
   G.uLegend(o,'A  EQUIP      B  OPERATORS      LB / RB  TABS')
   G.navFocus.op='WZMOpFin'..(st.fi-st.ftop*FC)
   G.opRoot=o;menu:addElement(o)
   if G.pcRoot then pcall(G.pcRoot.SetAlpha,G.pcRoot,0) end
   local sk=opSkins(op) local cur=eqSkin(op) local s for _,x in ipairs(sk) do if x.ref==cur then s=x end end
   opPreview(op,s or sk[1])
  end
  local function opEvent(k)
   local st=G.op local list=opList(st.side) local n=#list
   -- the mouse wheel (w = up, W = down): the operator row left / right, the skins and finisher rows up / down
   if k=='w' or k=='W' then
    if st.mode=='grid' then k=(k=='w') and '<' or '>' else k=(k=='w') and 'U' or 'D' end
    if st.mode=='skin' and k=='D' then local op=list[st.idx] if op and math.ceil((st.sidx or 1)/3)>=math.ceil(#opSkins(op)/3) then return end end
   end
   G.navShown=true
   if st.mode=='fin' then
    local op=list[st.idx] local l=op and opExecs(op) or {}
    if k=='B' or k=='Y' then st.mode='grid';st.sidx=nil;opBuild() return end
    if k=='A' then if op and l[st.fi] then equipExec(op,l[st.fi]) end opBuild() return end
    if k=='l' or k=='r' then return end
    local d=(k=='<' and -1) or (k=='>' and 1) or (k=='U' and -FC) or (k=='D' and FC) or 0
    if d~=0 and #l>0 then local i=st.fi+d if i>=1 and i<=#l then st.fi=i;opBuild() end end
    return
   end
   if k=='Y' and list[st.idx] then G.opFinOpen() return end
   if (k=='l' or k=='r') and st.side==2 then return end
   if k=='l' or k=='r' then local s=(k=='l') and 0 or 1 if s~=st.side then st.side=s;st.idx=1;st.left=0;st.mode='grid';st.sidx=nil;opBuild() end return end
   if st.mode=='skin' then
    local op=list[st.idx] local sk=op and opSkins(op) or {}
    if k=='B' then st.mode='grid';st.sidx=nil;opBuild() return end
    if k=='A' then if sk[st.sidx] then equipSkin(op,sk[st.sidx]) end opBuild() return end
    local j=G.cardStep(k,st.sidx or 1,#sk,3,3) if j then st.sidx=j;opBuild() elseif k=='D' then st.mode='grid';st.sidx=nil;opBuild() end
    return
   end
   if k=='B' then G.opClose() return end
   if k=='A' then if list[st.idx] then equipOp(list[st.idx]);opBuild() end return end
   if k=='U' then if list[st.idx] and #opSkins(list[st.idx])>0 then st.mode='skin';opBuild() end return end
   local d=(k=='<' and -1) or (k=='>' and 1) or 0
   if d==0 or n==0 then return end
   local i=st.idx+d
   if i<1 or i>n then return end
   st.idx=i;st.sidx=nil;st.stop=0;opBuild()
  end

  ------------------------------------------------------------------------------------------------ LOADOUTS
  local NLO=10
  function G.nowMs() local ok,v=pcall(function() return Engine.GetMilliseconds() end) return ok and tonumber(v) or 0 end
  local function loData(i) local ok,v=pcall(LOADOUT.GetLoadoutPlayerData,0,i-1) return ok and v or nil end
  local function get(fn) local ok,v=pcall(fn) if ok then return v end end
  local function loName(lo,i) local n=lo and clean(get(function() return lo.name:get() end)) or '' if n=='' then n='CUSTOM LOADOUT '..i end return U(n) end
  local function wName(lo,s) return G.wsName(lo.weaponSetups[s]) end
  -- a weapon's picture: the colour side view (progression image), else the HUD silhouette
  local function wImg(lo,s) return G.wsPic(get(function() return lo.weaponSetups[s] end)) end
  local function eqRef(lo,s) return get(function() return lo.equipmentSetups[s].equipment:get() end) end
  -- [hiddenops] equipment blueprints: no menu of the mobile game lists any. They are the plain item plus
  -- equipmentSetups[slot].variantID; the pickers show them after the plain items (ref '<item>#<variant>'). The variant is
  -- the one of WEAPON.GenerateWeaponTableFromID(loot id), not the number in the loot name (frag_v3522 = 3); a wrong one
  -- leaves the player without a lethal. The 7th of 3.10, Heat Raynade (60293), has no plain item (thermobaric grenade) to sit on.
  local EQBP={{s=0,e='equip_frag',v=1,n='WUMPA',i='frag_v1'},{s=0,e='equip_frag',v=2,n='GRAVE DIGGER',i='frag_v3'},
   {s=0,e='equip_frag',v=3,n='AGGRESSIVE ACTION',i='frag_v3522'},{s=0,e='equip_throwing_knife',v=1,n='DELIVERANCE',i='throwing_knife05_v0'},
   {s=0,e='equip_throwing_knife',v=2,n='ICE SPIKE',i='throwing_knife04_v0'},{s=1,e='equip_smoke',v=1,n='BLACKCELL SMOKE',i='smoke_v1'}}
  local function eqVar(lo,s)
   local e=eqRef(lo,s) local v=tonumber(get(function() return lo.equipmentSetups[s].variantID:get() end)) or 0
   if v>0 then for _,b in ipairs(EQBP) do if b.s==s and b.e==e and b.v==v then return b end end end
  end
  local function eqCur(lo,s) local b=eqVar(lo,s) if b then return b.e..'#'..b.v end return eqRef(lo,s) end
  local function isBR() return get(function() return LOADOUT.GetLoadoutStatsGroup() end)==6 end
  -- [section] the side picked on the start screen fixes the loadout mode: WARZONE = battle royale loadouts only,
  -- MULTIPLAYER = multiplayer loadouts only (nil: no side picked, both as before)
  local function secBR() local sc=G.section and G.section() if sc=='wz' then return true elseif sc=='mp' then return false end return nil end
  local function none(r) return r==nil or r=='' or r=='none' or r=='specialty_null' end
  local function eqInfo(r) if none(r) then return 'NONE',nil end return U(L(get(function() return EQUIPMENT.GetName(r) end))),get(function() return EQUIPMENT.GetImage(r) end) end
  local function perkInfo(r) if none(r) then return 'NONE',nil end return U(L(get(function() return PERK.GetNameByRef(r) end))),get(function() return PERK.GetIconByRef(r) end) end
  local function superInfo(r) if none(r) then return 'NONE',nil end local n=U(L(get(function() return SUPER.GetName(r) end))) if n=='' then n=U(tostring(r)) end return n end
  local function streakInfo(r) if none(r) then return 'NONE',nil end local b=get(function() return STREAK.GetBundleByRef(r) end) if not b then return U(tostring(r)),nil end return U(L(get(function() return STREAK.GetName(b) end))),get(function() return STREAK.GetIcon(b) end) end
  -- [lolang] (2026-12-23) the game's own lists are in the player's language: "MEHRSPIELER", "EIGENE AUSRUESTUNG 3". We looked for the English
  -- texts, so with any other language a loadout was never switched: the page showed loadout 3 and GUNSMITH changed loadout 1. Which loadout a text
  -- names: its own name, else (no name of its own) the number at the end. The mode list is the other one.
  local function loNum(t)
   local k=K(t)
   if k~='' then for i=1,NLO do local lo=loData(i) local n=lo and clean(get(function() return lo.name:get() end)) or '' if n~='' and K(U(n))==k then return i end end end
   local n=tonumber(tostring(t):match('(%d+)%s*$')) if not n or n<1 or n>NLO then return nil end
   local lo=loData(n) if clean(lo and get(function() return lo.name:get() end) or '')=='' or K(loName(lo,n))==k then return n end
  end
  local function dropdowns(menu)
   local mode,lo local l={}
   local function w(e,d) if not e or d>18 then return end if e._typeName=='MobileGenericDropdownButton' then l[#l+1]=e end local c=e:getFirstChild() while c do w(c,d+1) c=c:getNextSibling() end end
   w(menu,0)
   for _,e in ipairs(l) do if loNum(U(table.concat(texts(e),' '))) then lo=lo or e else mode=mode or e end end
   if #l>1 and not (mode and lo) then mode,lo=l[1],l[2] end   -- the mode comes first
   return mode,lo
  end
  -- every dropdown list button in the tree (the mode and the loadout dropdowns have a list each)
  local function listButton(match)
   local hit
   local function w(e,d) if hit or not e or d>30 then return end
    if tostring(e.id):find('MobileGenericDropdownListButton',1,true) then local t=U(table.concat(texts(e),' ')) if t~='' and match(t,e) then hit=e return end end
    local c=e:getFirstChild() while c do w(c,d+1) c=c:getNextSibling() end end
   w(LUI.primaryRoot,0) return hit
  end
  -- which custom loadout the hidden Gear Up shows (its dropdown text)
  local function hubIdx(menu)
   local _,lo=dropdowns(menu) if not lo then return nil end
   local t=U(table.concat(texts(lo),' '))
   return loNum(t)
  end
  function G.loClose()
   pcall(G.pkClose)
   local o=G.loRoot;G.loRoot=nil;G.loFor=nil;G.loAct=nil;G.navFocus.lo=nil
   if o then pcall(function() o:RemoveFromParent() end) end
  end
  local function slot(menu,cont,id) local c=cont and find(menu,cont,0) or menu return c and find(c,id,0) end
  local function loBuild(menu)
   G.loClose()
   local o=LUI.UIElement.new();o.id='WZMLoadouts';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
   G.navItems[o]={}
   local W={}
   local C,ut=G.UC,G.ut
   R(o,-1600,-900,3200,1800,C.bg,1)
   tabBar(o,2)
   W.tab={} G.loSecN=0
   local sb=secBR() W.sb=sb
   -- left: the ten loadouts
   if sb~=nil then G.uhead(o,'LOADOUTS',-904,-420,400,sb and 'WARZONE' or 'MULTIPLAYER') end
   for i,t in ipairs(sb==nil and {'MULTIPLAYER','BATTLE ROYALE'} or {}) do
    W.tab[i]={t=T(o,t,-904+(i-1)*200,-424,190,30,22,true,C.gr),u=R(o,-904+(i-1)*200,-394,150,3,C.ye,0)}
    local br=(i==2)
    H(o,o,'WZMLoTab'..i,-904+(i-1)*200,-430,190,40,function() if isBR()~=br then G.loKeepBR=br;G.loKeep=1;G.navFocus.lo='WZMLoRow1';G.loAct={kind='mode',br=br,step=0} end end)
   end
   W.rows={}
   for i=1,NLO do
    local y=-384+(i-1)*84
    W.rows[i]={bg=R(o,-904,y,400,74,C.card,1),bar=R(o,-904,y,5,74,C.ye,0),name=T(o,'',-882,y+11,370,28,23,true,C.wh),sub=T(o,'',-882,y+43,370,22,17,true,C.gr)}
    local ii=i
    H(o,o,'WZMLoRow'..i,-904,y,400,74,function() G.navFocus.lo='WZMLoRow'..ii;G.loKeep=ii;if G.loCur~=ii then G.loAct={kind='lo',i=ii,step=0};G.loCur=ii end end)
   end
   -- middle: the chosen loadout
   W.title=T(o,'',-460,-420,600,26,23,true,C.wh)
   local function fwd(cont,id) return function() if G.loAct then return end press(slot(menu,cont,id)) end end
   local function frame(x,y,w,h) return {R(o,x,y,w,3,C.ye,0),R(o,x,y+h-3,w,3,C.ye,0),R(o,x,y,3,h,C.ye,0),R(o,x+w-3,y,3,h,C.ye,0)} end
   G.loSel=G.loSel or 1 W.fr={}
   for s=1,2 do
    local y=-384+(s-1)*224 local ws=s
    R(o,-460,y,960,212,C.card,1) T(o,s==1 and 'PRIMARY' or 'SECONDARY',-434,y+22,400,24,19,true,C.gr)
    W['w'..s]=T(o,'',-434,y+50,520,46,38,true,C.wh) W['wsub'..s]=T(o,'',-434,y+102,520,26,20,true,C.gr) W['wi'..s]=I(o,nil,104,y+12,376,188)
    W.fr[s]=frame(-460,y,960,212)
    H(o,o,'WZMLoWeapon'..s,-460,y,960,212,function() if G.loSel==ws then G.pkOpen('weapon',ws-1,'WZMLoWeapon'..ws) else G.loSel=ws end end)
   end
   local function card(id,x,y,w,h,label,act) R(o,x,y,w,h,C.card,1) T(o,label,x+96,y+18,w-106,22,17,true,C.gr) H(o,o,id,x,y,w,h,act)
    return I(o,nil,x+16,y+(h-64)/2,64,64),T(o,'',x+96,y+44,w-104,30,21,true,C.wh) end
   for k,e in ipairs({{'WZMLoTactical','TACTICAL','equip',1},{'WZMLoLethal','LETHAL','equip',0},{'WZMLoField','FIELD UPGRADE','field',0}}) do
    W['ei'..k],W['e'..k]=card(e[1],-460+(k-1)*324,64,312,92,e[2],function() G.pkOpen(e[3],e[4],e[1]) end) end
   W.pi={} W.p={}
   for k,l in ipairs({'PERK','PERK','BONUS PERK','ULTIMATE PERK'}) do local kk=k
    W.pi[k],W.p[k]=card('WZMLoPerk'..k,-460+((k-1)%2)*486,168+math.floor((k-1)/2)*104,474,92,l,function() G.pkOpen('perk',kk,'WZMLoPerk'..kk) end) end
   W.ki={} W.k={}
   for k=1,3 do local kk=k W.ki[k],W.k[k]=card('WZMLoStreak'..k,-460+(k-1)*324,376,312,92,'KILLSTREAK',function() G.pkOpen('streak',kk,'WZMLoStreak'..kk) end) end
   W.msg=T(o,'',-460,484,960,30,22,false,C.ye)   -- [perkfree] perk set message
   -- right: the selected gun
   G.uhead(o,'SELECTED',544,-420,360) R(o,544,-384,360,868,C.card,1)
   W.sn=T(o,'',568,-364,325,42,30,true,C.wh) W.ss=T(o,'',568,-318,325,26,20,true,C.gr) W.si=I(o,nil,564,-284,320,160)
   T(o,'ATTACHMENTS',568,-100,312,26,21,true,C.gr) W.sa=ut(o,'',568,-100,312,26,21,'r',C.wh) R(o,568,-64,312,1,C.line,1)
   local function btn(id,label,y,yellow,act) R(o,568,y,312,66,yellow and C.ye or C.btn,1) T(o,label,568,y+17,312,32,25,false,yellow and 723466 or C.wh) H(o,o,id,568,y,312,66,act) end
   T(o,'BUILD CODE',568,-40,200,26,21,true,C.gr) W.bct=ut(o,'',568,-38,312,24,19,'r',C.ye) W.bc=T(o,'',568,-6,325,34,27,true,C.wh)
   for k=1,2 do local x=568+(k-1)*160 R(o,x,40,152,56,C.btn,1) T(o,k==1 and 'COPY' or 'ENTER',x,55,152,28,22,false,C.wh)
    H(o,o,'WZMLoCode'..k,x,40,152,56,function() if k==1 then G.bcCopy(W.bcv) else G.bcOpen((G.loSel or 1)-1,'WZMLoCode2') end end) end
   R(o,568,118,312,1,C.line,1)
   btn('WZMLoGunsmith1','GUNSMITH',316,true,function() fwd(G.loSel==2 and 'SecondaryWeapon' or 'PrimaryWeapon','GunsmithButton')() end)
   btn('WZMLoChange','CHANGE WEAPON',394,false,function() G.pkOpen('weapon',(G.loSel or 1)-1,'WZMLoWeapon'..(G.loSel or 1)) end)
   G.uLegend(o,'A  SELECT      LB / RB  TABS      B  BACK')
   G.loW=W;G.loRoot=o;G.loFor=menu
   G.loCur=hubIdx(menu) or 1
   G.navFocus.lo='WZMLoRow'..G.loCur
   menu:addElement(o)
   G.log[#G.log+1]='log:loadouts page built ('..(isBR() and 'battle royale' or 'multiplayer')..', loadout '..G.loCur..')'
  end
  local function loUpdate(menu)
   local W=G.loW if not W then return end
   if secBR()~=W.sb and not G.loAct then loBuild(menu) W=G.loW if not W then return end end   -- [section] side changed: new header
   local br=isBR()
   for i=1,#W.tab do local sel=(i==2)==br setC(W.tab[i].t,sel and WHT or G.UC.gr);setA(W.tab[i].u,sel and 1 or 0) end
   do local want=secBR()   -- [section] wrong mode (e.g. the side was switched): switch the hidden Gear Up over
    if want~=nil and br~=want and not G.loAct and (G.loSecN or 0)<4 then G.loSecN=(G.loSecN or 0)+1
     G.loKeepBR=want;G.loKeep=1;G.navFocus.lo='WZMLoRow1';G.loAct={kind='mode',br=want,step=0}
     G.log[#G.log+1]='log:loadouts: side '..(want and 'warzone' or 'multiplayer')..', switching the loadout mode' end end
   if not G.loAct then local h=hubIdx(menu) if h then G.loCur=h end end
   local cur=G.loCur or 1
   for i=1,NLO do local lo=loData(i) local r=W.rows[i]
    setT(r.name,loName(lo,i));setT(r.sub,lo and (wName(lo,0)..', '..wName(lo,1)) or '')
    setA(r.bar,i==cur and 1 or 0);setC(r.bg,i==cur and G.UC.btn or G.UC.card)
   end
   local lo=loData(cur) if not lo then return end
   for s=1,2 do
    setT(W['w'..s],wName(lo,s-1));setImg(W['wi'..s],wImg(lo,s-1))
    local t=texts(slot(menu,s==1 and 'PrimaryWeapon' or 'SecondaryWeapon','WeaponButton'))
    local sub={} for _,v in ipairs(t) do if U(v)~=wName(lo,s-1) then sub[#sub+1]=U(v) end end
    setT(W['wsub'..s],G.loAct and '' or table.concat(sub,'   |   '))
    for _,e in ipairs(W.fr[s]) do setA(e,G.loSel==s and 1 or 0) end
    if G.loSel==s then setT(W.sn,wName(lo,s-1)) setT(W.ss,s==1 and 'PRIMARY' or 'SECONDARY') setImg(W.si,wImg(lo,s-1))
     local n,ref=0,nil pcall(function() local ws=lo.weaponSetups[s-1] for i=0,(GUNSMITH.maxMods or 5)-1 do ref=ws.attachmentSetup[i].attachment:get() if type(ref)=='string' and ref~='' and ref~='none' then n=n+1 end end end)
     setT(W.sa,n..' / 5') local ok,c=pcall(G.bcOf,lo.weaponSetups[s-1]) W.bcv=ok and c or '' setT(W.bc,W.bcv~='' and W.bcv or 'IN THE GUNSMITH') setT(W.bct,G.bcJust(W.bcv) and 'COPIED' or '') end
   end
   setT(W.title,loName(lo,cur))
   local function eqShow(s) local b=eqVar(lo,s) if b then return b.n,'loot_icon_equipment_'..b.i end return eqInfo(eqRef(lo,s)) end
   local n,i=eqShow(1) setT(W.e1,n);setImg(W.ei1,i)
   n,i=eqShow(0) setT(W.e2,n);setImg(W.ei2,i)
   do local r=get(function() return lo.fieldUpgrades[0]:get() end) setT(W.e3,superInfo(r));setImg(W.ei3,(not none(r)) and get(function() return SUPER.GetImage(r) end) or nil) end
   do local pp=G.loPerks and G.loPerks(lo) or {} for k=1,4 do local pn,pi=perkInfo(pp[k]) setT(W.p[k],pn);setImg(W.pi[k],pi) end end
   if W.msg then local m=G.loMsg local on=false
    if m then m.n=(m.n or 0)+1 if (m.at or 0)>0 then on=(G.nowMs()-m.at)<12000 else on=m.n<60 end end
    setT(W.msg,on and m.t or '') if m and not on then G.loMsg=nil end end
   if br then
    for k=1,3 do setT(W.k[k],k==1 and 'MULTIPLAYER ONLY' or '');setImg(W.ki[k],nil) end
   else
    for k=1,3 do local sn,si=streakInfo(get(function() return PLAYER_DATA.IO(0,LOADOUT.GetLoadoutStatsGroup()).squadMembers.killstreakSetups[k-1].killstreak:get() end)) setT(W.k[k],sn);setImg(W.ki[k],si) end
   end
   -- the hub's own widgets stay hidden (it re-shows some of them when it refreshes)
   if not G.loAct then local c=menu:getFirstChild() while c do if c~=G.loRoot and c~=G.pkRoot then hide(c) end c=c:getNextSibling() end end
  end
  -- switch the hidden Gear Up (mode / loadout dropdowns): open the dropdown, next tick press the list entry
  local function loActTick(menu)
   local a=G.loAct if not a then return end
   a.tries=(a.tries or 0)+1
   if a.tries>15 then G.loAct=nil;G.log[#G.log+1]='log:loadouts: switch gave up ('..a.kind..')' return end
   local mode,lo=dropdowns(menu)
   if a.step==0 then
    -- the dropdown only opens while it takes input: give it back to the dropdown and its containers (hidden again after)
    local dd=(a.kind=='mode') and mode or lo
    local e=dd while e and e~=menu do
     if e._wzmLoHid then e._wzmLoHid=nil for _,f in ipairs({'SetHandleMouseTree','SetHandleTouchTree','SetHandleMouse'}) do if e[f] then pcall(e[f],e,true) end end if e.SetFocusable then pcall(e.SetFocusable,e,true) end end
     e=e:getParent() end
    press(dd);a.step=1 return
   end
   local b
   if a.kind=='mode' then   -- [lolang] the two entries of the mode list: the one with a name we know, else by their order (Warzone, multiplayer)
    local m,bi,mi={} listButton(function(t,e) if not loNum(t) and #m<2 then m[#m+1]=e
      if t:find('WARZONE',1,true) or t:find('BATTLE ROYALE',1,true) then bi=bi or #m elseif t:find('MULTIPLAYER',1,true) then mi=mi or #m end end end)
    if #m==2 then bi=bi or (mi==1 and 2 or 1) mi=mi or (bi==1 and 2 or 1) b=m[a.br and bi or mi] end
   else b=listButton(function(t) return loNum(t)==a.i end) end
   if b then press(b);G.loAct=nil
    if a.kind=='mode' then G.loCur=1 if G.loKeep and G.loKeep~=1 then G.loAct={kind='lo',i=G.loKeep,step=0};G.loCur=G.loKeep end end
    G.log[#G.log+1]='log:loadouts: '..(a.kind=='mode' and (a.br and 'battle royale' or 'multiplayer') or ('loadout '..a.i))
   end
  end
  ------------------------------------------------------------------------------------------------ OUR PICKERS
  -- Every LOADOUTS slot opens our own picker on top of the page (no mobile menu): weapons by class (WEAPON.EquipBaseWeapon,
  -- the same call the game's variant menu makes: it resets the setup with the default parts), tactical / lethal
  -- (EQUIPMENT.SetEquippedEquipment), field upgrade, perks and killstreaks (written straight into the loadout's player
  -- data; the equipment store saves them). Perks: free choice for each slot (2 base, bonus, ultimate) plus 2 extra slots
  -- (extraPerks[1..2], the game keeps them in every loadout but the mobile menu never fills them).
  local PC,PR=5,4
  local PCW,PCH=356,152
  G.pk=G.pk or {}
  local WCLS={{'ar','ASSAULT RIFLES'},{'sm','SMGS'},{'sh','SHOTGUNS'},{'lm','LMGS'},{'br','BATTLE RIFLES'},{'dm','MARKSMAN'},{'sn','SNIPERS'},{'pi','PISTOLS'},{'la','LAUNCHERS'},{'me','MELEE'}}
  local function wList()
   if G.pkW then return G.pkW end
   local rank={} for i,c in ipairs(WCLS) do rank[c[1]]=i end
   local l,seen={},{}
   local ok,all=pcall(WEAPON.GetAllWeapons,0)
   for _,v in ipairs(ok and type(all)=='table' and all or {}) do
    -- [gunlist] the bundle also holds other texts (weapon_shotgun, ...), more of them once the gun was looked at, in no fixed order:
    -- the gun is the name that is there with _mp too. The last text counted before, so a gun was missing by chance, until the restart
    local base local has={}
    pcall(function() for _,b in pairs(v.bundleData) do if type(b)=='string' and b~='' then has[b]=true end end end)
    -- [bo6list] BO6 guns (t10_ar_p02_aking74: the class is the 2nd part, the end has an underscore) by their t10_ prefix
    local function kind(b) return b:match('_(%a%a)_%w+$') or b:match('^t10_(%a%a)_') end
    for b in pairs(has) do local c=not b:find('_mp$') and kind(b) if c and rank[c] and (has[b..'_mp'] or not base) then base=b end end
    local cls=base and kind(base)
    if base and cls and rank[cls] and not seen[base] then
     seen[base]=true
     local n=U(clean(get(function() return WEAPON.GetName(base) end))) if n=='' then n=U(base) end
     local m=get(function() return WEAPON.GetProgressionImage(base) end)
     if type(m)~='string' or m=='' or m=='white' or m=='ui_shared_transparent' then m=get(function() return WEAPON.GetImage(base) end) end
     if m=='white' then m=nil end
     l[#l+1]={ref=base,name=n,img=m,cls=cls,wide=true}
    end
   end
   table.sort(l,function(a,b) if a.cls~=b.cls then return rank[a.cls]<rank[b.cls] end return a.name<b.name end)
   if #l>0 then G.pkW=l G.log[#G.log+1]='log:weapon list: '..#l..' guns' end
   return l
  end
  G.wListAll=wList
  local function eqList(slot)
   G.pkE=G.pkE or {}
   if G.pkE[slot] then return G.pkE[slot] end
   local prev=get(function() return EQUIPMENT.GetEquipmentIndex(0) end)
   pcall(EQUIPMENT.SetEquipmentIndex,0,slot)
   local ok,d=pcall(EQUIPMENT.GetEquipmentsData,0)
   if prev~=nil then pcall(EQUIPMENT.SetEquipmentIndex,0,prev) end
   local l={}
   for _,v in ipairs(ok and type(d)=='table' and d or {}) do local n,i=eqInfo(v.ref) l[#l+1]={ref=v.ref,name=n,img=v.image or i} end
   if #l==0 then
    -- EQUIPMENT.GetEquipmentsData needs the game's equipment menu; outside it: the loot definitions (type 5)
    local ORDER={[0]={'equip_frag','equip_semtex','equip_molotov','equip_thermite','equip_c4','equip_claymore','equip_at_mine','equip_bunkerbuster','equip_throwing_knife'},
                 [1]={'equip_flash','equip_concussion','equip_smoke','equip_shockstick','equip_decoy','equip_binoculars','equip_adrenaline','equip_hb_sensor','equip_snapshot_grenade','equip_gas_grenade'}}
    local have={} local ok2,defs=pcall(LOOT.GetItemsDefsForType,5)
    for _,v in ipairs(ok2 and type(defs)=='table' and defs or {}) do if v.ref and v.isUnlocked~=false then have[v.ref]=clean(v.localizedName) end end
    for _,r in ipairs(ORDER[slot] or {}) do if have[r] then local n,i=eqInfo(r) if n=='' or n=='NONE' then n=U(have[r]) end l[#l+1]={ref=r,name=n,img=i} end end
   end
   if #l>0 then
    for _,b in ipairs(EQBP) do if b.s==slot then l[#l+1]={ref=b.e..'#'..b.v,base=b.e,var=b.v,name=b.n,img='loot_icon_equipment_'..b.i} end end   -- [hiddenops]
    G.pkE[slot]=l
   end
   return l
  end
  local function fuList()
   if G.pkF then return G.pkF end
   local ok,d=pcall(SUPER.GetAllFieldUpgrades,0) local l={}
   for _,v in ipairs(ok and type(d)=='table' and d or {}) do l[#l+1]={ref=v.ref,name=superInfo(v.ref),img=get(function() return SUPER.GetImage(v.ref) end)} end
   if #l>0 then G.pkF=l end
   return l
  end
  local function perkAll()
   if G.pkP then return G.pkP end
   local l,seen={},{}
   for i=0,250 do
    local ok,r=pcall(PERK.GetBundleRefForIndex,i)
    if not ok or r==nil then if i>40 then break end
    elseif type(r)=='string' and not none(r) and not seen[r] then
     seen[r]=true
     local ic=get(function() return PERK.GetIconByRef(r) end) local ty=tonumber(get(function() return PERK.GetTypeByRef(r) end))
     if type(ic)=='string' and ic:find('mgl_ui_icon_perks',1,true) and ty and ty>=1 and ty<=3 then
      local n=perkInfo(r) l[#l+1]={ref=r,name=n,img=ic,ty=ty}
     end
    end
   end
   table.sort(l,function(a,b) if a.ty~=b.ty then return a.ty<b.ty end return a.name<b.name end)
   if #l>0 then G.pkP=l end
   return l
  end
  -- Perks are perk packages: loadouts[i].equippedPerkPackageIndex 0..4 = the game's default packages, 5..9 = the 5
  -- custom packages (customPerkPackage[0..4].perks[0..3] + name, per stats group). In a match only the package counts
  -- (loadoutPerks / extraPerks are ignored). A perk change: the loadout gets the package that holds exactly its 4 perks
  -- (a default one, or a custom one with the same perks), else its own custom package (when no other loadout uses it),
  -- else a free custom package.
  local function pkgIdx(lo) return tonumber(get(function() return lo.equippedPerkPackageIndex:get() end)) or 0 end
  local function pkgPerks(idx)
   -- (PERK.GetPerkPackageData answers with a default package for a custom index on mobile: read custom ones directly)
   local t={} local ok,d
   if idx>=5 then ok,d=pcall(PERK.GetPerkPackageDataFromPlayerData,0,idx-5) else ok,d=pcall(PERK.GetPerkPackageData,0,idx) end
   if ok and type(d)=='table' and type(d.perks)=='table' then for k=1,4 do t[k]=d.perks[k] end end
   return t
  end
  -- [perkshare] (#0073, 2026-12-16) 10 loadouts, 5 custom packages: when all 5 are taken the last one (index 9, named
  -- 'SHARED') serves every loadout that has no package of its own. Such a loadout's perks are kept in the loadout itself
  -- (loadoutPerks[0..2] + extraPerks[0]); the one selected on the loadouts page is written into the package (G.perkSync).
  -- Not in a match: the server keeps the packages it read at the match start (tested: 12 switches with the package
  -- rewritten just before gave other loadouts' perks), so there every loadout on the shared package has the perks of the
  -- one selected before the match, and the in-match page shows exactly that.
  local SHI=9
  local function perkPd() return PLAYER_DATA.IO(0,get(function() return LOADOUT.GetLoadoutStatsGroup() end) or 3) end
  local function perkShared() return get(function() return perkPd().customPerkPackage[SHI-5].name:get() end)=='SHARED' end
  local function recNode(lo,q) if q<=3 then return lo.loadoutPerks[q-1] end return lo.extraPerks[0] end
  local function recGet(lo) local t={} for q=1,4 do t[q]=get(function() return recNode(lo,q):get() end) end return t end
  local function recSet(lo,t) for q=1,4 do pcall(function() local n,v=recNode(lo,q),t[q] or 'specialty_null' if n:get()~=v then n:set(v) end end) end end
  local function loPerks(lo) local x=pkgIdx(lo) if x==SHI and perkShared() then return recGet(lo) end return pkgPerks(x) end
  -- the shared package gets this loadout's perks (nothing to do for a loadout with its own / a default package)
  function G.perkMat(i)
   local lo=i and loData(i) if not lo or pkgIdx(lo)~=SHI or not perkShared() then return false end
   local t,pk,n=recGet(lo),perkPd().customPerkPackage[SHI-5].perks,0
   for q=1,4 do pcall(function() local v=t[q] or 'specialty_null' if pk[q-1]:get()~=v then pk[q-1]:set(v);n=n+1 end end) end
   if n>0 then G.log[#G.log+1]='log:loadouts: shared perk set = loadout '..i..' ('..table.concat({tostring(t[1]),tostring(t[2]),tostring(t[3]),tostring(t[4])},' ')..')' end
   return true
  end
  G.pkgPerks=pkgPerks;G.pkgIdx=pkgIdx;G.loPerks=loPerks
  local function perkSet(lo,k,ref)
   local grp=get(function() return LOADOUT.GetLoadoutStatsGroup() end) or 3
   local pd=PLAYER_DATA.IO(0,grp)
   local want=loPerks(lo) want[k]=ref
   local sh=perkShared() local last=sh and 3 or 4   -- [perkshare] the shared package belongs to no loadout
   local function same(t) for j=1,4 do if t[j]~=want[j] then return false end end return true end
   local function cust(j) local t={} for q=1,4 do t[q]=get(function() return pd.customPerkPackage[j].perks[q-1]:get() end) end return t end
   local mine=pkgIdx(lo)
   -- [perkfree] (#0073) the other loadouts are told apart by their number: loData() hands out a new object per call,
   -- so `l~=lo` counted the edited loadout as a user of its own package and its own custom set was never reused
   local me=G.loCur or 1
   local function count() local u={} for i=0,NLO-1 do local l=loData(i+1) if l and i+1~=me then local x=pkgIdx(l) u[x]=(u[x] or 0)+1 end end return u end
   local users=count()
   local pick
   local defs={}
   for i=0,4 do local ok,d=pcall(PERK.GetDefaultPerkPackageForIndex,i) if ok and type(d)=='table' and type(d.perks)=='table' then defs[i]={d.perks[1],d.perks[2],d.perks[3],d.perks[4]} if same(defs[i]) then pick=i end end end
   if not pick then for j=0,last do if same(cust(j)) then pick=5+j end end end
   local function own() return mine>=5 and mine<=5+last and not users[mine] end
   if not pick and not own() then
    local free=false for j=0,last do if not users[5+j] then free=true end end
    if not free then
     -- [perkfree] none free: free some without changing any loadout's perks. A custom set equal to a default set ->
     -- its loadouts use the default one; two custom sets with the same perks -> their loadouts share the first one.
     local function eq(a,b) for q=1,4 do if a[q]~=b[q] then return false end end return true end
     local cs,remap,any={},{},false for j=0,last do cs[j]=cust(j) end
     for j=0,last do
      for i=0,4 do if not remap[5+j] and defs[i] and eq(cs[j],defs[i]) then remap[5+j]=i end end
      for j2=0,j-1 do if not remap[5+j] and not remap[5+j2] and eq(cs[j],cs[j2]) then remap[5+j]=5+j2 end end
      if remap[5+j] then any=true end
     end
     if any then
      local n=0
      for i=0,NLO-1 do local l=loData(i+1) if l then local x=pkgIdx(l) if remap[x] then pcall(function() l.equippedPerkPackageIndex:set(remap[x]) end) n=n+1 end end end
      G.log[#G.log+1]='log:loadouts: perk sets merged ('..n..' loadout(s) moved to an identical set)'
      users=count() mine=pkgIdx(lo)
     end
    end
   end
   if not pick then
    local slot
    if own() then slot=mine-5 end
    if not slot then for j=0,last do if not users[5+j] then slot=j break end end end
    if slot then
     for q=1,4 do local r=want[q] pcall(function() pd.customPerkPackage[slot].perks[q-1]:set(r or 'specialty_null') end) end
     pcall(function() pd.customPerkPackage[slot].name:set('CUSTOM '..(slot+1)) end)
     pick=5+slot
    else
     -- [perkshare] every package is taken: the last one becomes the shared one; the loadouts on it take its perks along
     if not sh then
      local c=cust(SHI-5) for i=1,NLO do local l=loData(i) if l and pkgIdx(l)==SHI then recSet(l,c) end end
      pcall(function() pd.customPerkPackage[SHI-5].name:set('SHARED') end) sh=true
      G.log[#G.log+1]='log:loadouts: all custom perk sets taken, the last one is shared now'
     end
     pick=SHI
     G.loMsg={t='ALL CUSTOM PERK SETS ARE TAKEN: SELECT THIS LOADOUT BEFORE THE MATCH TO PLAY WITH THESE PERKS, SWITCHING TO IT IN A MATCH DOES NOT LOAD THEM',at=G.nowMs()}
    end
   end
   pcall(function() lo.equippedPerkPackageIndex:set(pick) end)
   recSet(lo,want)   -- the loadout's own record (the mobile Gear Up reads it too)
   if sh then
    if pick==SHI then G.perkMat(me)
    elseif not users[SHI] then pcall(function() pd.customPerkPackage[SHI-5].name:set('CUSTOM '..(SHI-4)) end) end   -- nobody shares it any more
   end
   return true,'package '..pick
  end
  local function streakList()
   if G.pkS then return G.pkS end
   local ok,d=pcall(STREAK.GetStreaksData,0) local l={}
   for _,v in ipairs(ok and type(d)=='table' and d or {}) do
    local n=U(clean(get(function() return LocalizeString(v.name) end))) if n=='' then n=U(tostring(v.ref)) end
    l[#l+1]={ref=v.ref,name=n,img=v.icon,sub=tostring(v.kills or '')..' KILLS'}
   end
   if #l>0 then G.pkS=l end
   return l
  end
  local function streakNode(k) return PLAYER_DATA.IO(0,LOADOUT.GetLoadoutStatsGroup()).squadMembers.killstreakSetups[k-1].killstreak end
  -- what the picker shows: its title, items (filtered by the tab), the equipped ref, and how to equip
  local function pkSpec()
   local st=G.pk local lo=loData(G.loCur or 1) if not lo then return nil end
   if st.kind=='weapon' then
    local all=wList() local tabs={{nil,'ALL'}} local have={}
    for _,w in ipairs(all) do have[w.cls]=true end
    for _,c in ipairs(WCLS) do if have[c[1]] then tabs[#tabs+1]=c end end
    st.tab=math.max(1,math.min(st.tab or 1,#tabs))
    local cls=tabs[st.tab][1] local l={}
    for _,w in ipairs(all) do if not cls or w.cls==cls then l[#l+1]=w end end
    return {title=st.slot==0 and 'PRIMARY WEAPON' or 'SECONDARY WEAPON',items=l,tabs=tabs,
     cur=get(function() return lo.weaponSetups[st.slot].weapon:get() end),
     equip=function(it) local ok,err=pcall(WEAPON.EquipBaseWeapon,lo.weaponSetups[st.slot],it.ref) return ok,err end}
   elseif st.kind=='equip' then
    return {title=st.slot==0 and 'LETHAL' or 'TACTICAL',items=eqList(st.slot),cur=eqCur(lo,st.slot),
     equip=function(it)
      local ref=it.base or it.ref
      pcall(EQUIPMENT.SetEquippedEquipment,0,(G.loCur or 1)-1,st.slot,ref)
      local ok,err=true
      if eqRef(lo,st.slot)~=ref then ok,err=pcall(function() lo.equipmentSetups[st.slot].equipment:set(ref) end) end
      pcall(function() local n=lo.equipmentSetups[st.slot].variantID local v=it.var or 0 if tonumber(n:get())~=v then n:set(v) end end)
      return ok,err end}
   elseif st.kind=='field' then
    return {title='FIELD UPGRADE',items=fuList(),cur=get(function() return lo.fieldUpgrades[0]:get() end),
     equip=function(it) return pcall(function() lo.fieldUpgrades[0]:set(it.ref) end) end}
   elseif st.kind=='perk' then
    local k=st.slot local l={}
    local want=(k<=2 and 1) or (k==3 and 2) or 3
    -- the perks in the other slots are left out (one perk once)
    local cur=loPerks(lo) local used={} for j=1,4 do if j~=k and cur[j] then used[cur[j]]=true end end
    for _,p in ipairs(perkAll()) do if p.ty==want and not used[p.ref] then l[#l+1]=p end end
    local tl={'BASE PERK 1','BASE PERK 2','BONUS PERK','ULTIMATE PERK'}
    return {title=tl[k],items=l,cur=cur[k],equip=function(it) return perkSet(lo,k,it.ref) end}
   elseif st.kind=='streak' then
    local k=st.slot
    return {title='KILLSTREAK '..k,items=streakList(),cur=get(function() return streakNode(k):get() end),
     equip=function(it)
      -- a streak already in another slot swaps places with this slot's streak
      local mine=get(function() return streakNode(k):get() end)
      for j=1,3 do if j~=k and get(function() return streakNode(j):get() end)==it.ref then pcall(function() streakNode(j):set(mine or 'none') end) end end
      return pcall(function() streakNode(k):set(it.ref) end) end}
   end
  end
  function G.pkClose()
   local o=G.pkRoot;G.pkRoot=nil;G.navFocus.pk=nil;if o then pcall(function() o:RemoveFromParent() end) end
   if G.loRoot then pcall(G.loRoot.SetAlpha,G.loRoot,G.insFlow and 0 or 1) end
   -- the weapon picker's 3D model: the hub puts its operator (and the loadout's weapon) back
   if G.pkPrevRef then G.pkPrevRef=nil local m=G.pkFor if m then pcall(function() m:processEvent({name='new_loadout_selected_hub',controller=0}) end) end end
   G.pkFor=nil
  end
  local pkEquip,pkBuild
  -- Weapon picker: one list on the left, the focused weapon as a 3D model in the Gear Up scene on the right
  -- (MobileItemPreview.BuildViewer, as the game's own weapon menus do; the model's offsets are moved right while the
  -- picker is open). Closing fires the hub's new_loadout_selected_hub, which brings the operator back.
  G.pkShift=G.pkShift or {5,0,0}
  local function pkPreview(ref)
   if not ref or G.pkPrevRef==ref then return end
   G.pkPrevRef=ref
   local M=rawget(_G,'MobileItemPreview') if type(M)~='table' then return end
   if M.SendPreviewUpdateCommandToServer~=G.spuWrap then
    local orig=M.SendPreviewUpdateCommandToServer
    G.spuWrap=function(a,b,c,...)
     if G.pkRoot and G.pk and G.pk.kind=='weapon' and type(c)=='table' then local s=G.pkShift c={x=(c.x or 0)+s[1],y=(c.y or 0)+s[2],z=(c.z or 0)+s[3]} end
     return orig(a,b,c,...)
    end
    pcall(rawset,M,'SendPreviewUpdateCommandToServer',G.spuWrap)
   end
   local ok,t=pcall(WEAPON.GenerateWeaponTableFromRef,ref)
   if ok and type(t)=='table' and G.loRoot then pcall(M.BuildViewer,G.loRoot,0,{type=2,weaponTable=t},{allowRotation=true}) end
  end
  local function pkBuildW(menu,sp)   -- [ui2] (Luka 2026-12-19) the gun in the scene, its name and values on the left, the guns as picture cards in one row under it ("should only be one row"), the classes as tabs
   local st=G.pk local list=sp.items local n=#list local C,ut,WY=G.UC,G.ut,G.CR.y
   st.idx=math.max(1,math.min(st.idx or 1,math.max(n,1)))
   local o=LUI.UIButton.new();o.id='WZMPicker';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0) G.rootTap(o)
   G.navItems[o]={}
   R(o,-1600,WY-72,3200,900,C.bg,0.94)
   G.ubar(o,G.insFlow and 'STASH GUN' or 'LOADOUT '..(G.loCur or 1),function() G.uiBack() end,G.insFlow and {{'WEAPON'},{'GUNSMITH'}} or {{(sp.title:gsub('%s+WEAPON$',''))..' WEAPON'}},1)
   local nt=#sp.tabs local step=math.min(200,1812/math.max(nt,1))   -- the classes (LB / RB)
   for i,t in ipairs(sp.tabs) do local x=-904+(i-1)*step local ii=i local on=i==st.tab
    R(o,x,WY-58,step-6,46,on and C.btn or C.card,1) if on then R(o,x,WY-15,step-6,3,C.ye,1) end ut(o,t[2],x,WY-46,step-6,24,#t[2]>12 and 15 or 18,'c',on and C.wh or C.gr)
    H(o,o,'WZMPkTab'..i,x,WY-58,step-6,46,function() if st.tab~=ii then st.tab=ii;st.idx=1;st.top=0;pkBuild() end end) end
   local foc=G.cardRow(o,'WZMPkCell',st,list,function(v) return v.ref==sp.cur end,function() pkEquip() end,function() pkBuild() end)
   local it=list[st.idx]
   if it then
    local cn='' for _,c in ipairs(WCLS) do if c[1]==it.cls then cn=c[2] end end
    local ok,wt=pcall(WEAPON.GenerateWeaponTableFromRef,it.ref) local a=ok and G.gunStats(wt) or nil
    R(o,-904,-424,372,a and 400 or 100,C.bg,0.8) ut(o,it.name,-884,-412,340,48,#it.name>14 and 28 or 38,'l',C.wh) ut(o,cn..((it.ref==sp.cur) and '   |   EQUIPPED' or ''),-884,-360,340,24,18,'l',(it.ref==sp.cur) and C.ye or C.gr)
    if a then G.ustats(o,-316,a,nil,-884,1) end
    if it.ref~=sp.cur or G.insFlow then G.ubtn(o,'WZMPkEquip',G.insFlow and 'TO GUNSMITH' or 'EQUIP',604,-424,300,66,true,function() pkEquip() end) end
    G.ubtn(o,'WZMPkCode','ENTER BUILD CODE',604,-350,300,54,false,function() G.bcOpen(st.slot,st.from,true) end,21)   -- [buildcode]
   end
   G.uLegend(o,'A  EQUIP      Y  BUILD CODE      LB / RB  CLASS      B  BACK')
   G.navFocus.pk=foc
   G.pkRoot=o;menu:addElement(o)
   if G.loRoot then pcall(G.loRoot.SetAlpha,G.loRoot,0) end
   if it then G.pkPv={ref=it.ref,n=0,f=pkPreview} end   -- shown once the choice stands still for a moment (pvTick): 30 at once cut the menu off its server ("lost connection to host")
  end
  pkBuild=function()
   local menu=G.pkFor if not menu then return end
   if G.pk.kind=='code' then return G.bcPage() end   -- [buildcode]
   local old=G.pkRoot;G.pkRoot=nil
   if old then pcall(function() old:RemoveFromParent() end) end
   local st=G.pk local sp=pkSpec() if not sp then return end
   if st.kind=='weapon' then return pkBuildW(menu,sp) end
   local list=sp.items local n=#list
   st.idx=math.max(1,math.min(st.idx or 1,math.max(n,1)))
   local o=LUI.UIButton.new();o.id='WZMPicker';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0) G.rootTap(o)
   G.navItems[o]={}
   local C=G.UC local PNL,DRK,WHT,GRY=C.card,C.bg,C.wh,C.gr   -- [ui2]
   R(o,-1600,-540,3200,1080,DRK,1)
   G.ubar(o,'LOADOUT '..(G.loCur or 1),function() G.uiBack() end,{{sp.title}},1)
   local gy=-384
   if sp.tabs then
    local x=-904
    for i,t in ipairs(sp.tabs) do
     local w=40+#t[2]*15 local sel=(i==st.tab)
     R(o,x,-424,w,50,sel and C.btn or PNL,1) T(o,t[2],x,-412,w,30,20,false,sel and WHT or GRY)
     if sel then R(o,x,-378,w,4,ACC,1) end
     local ii=i
     H(o,o,'WZMPkTab'..i,x,-424,w,50,function() if st.tab~=ii then st.tab=ii;st.idx=1;st.top=0;pkBuild() end end)
     x=x+w+8
    end
    gy=-350
   end
   local maxTop=math.max(0,math.ceil(n/PC)-PR)
   local row=math.floor((st.idx-1)/PC)
   st.top=st.top or 0
   if row<st.top then st.top=row elseif row>st.top+PR-1 then st.top=row-PR+1 end
   st.top=math.max(0,math.min(st.top,maxTop))
   for k=1,PC*PR do
    local i=st.top*PC+k local it=list[i]
    if it then
     local c=(k-1)%PC local r=math.floor((k-1)/PC)
     local x=-904+c*(PCW+7) local y=gy+r*(PCH+14)
     local isEq=(it.ref==sp.cur) or (none(it.ref) and none(sp.cur))
     R(o,x,y,PCW,PCH,PNL,1)
     if it.wide then I(o,it.img,x+(PCW-200)/2,y+6,200,100) elseif it.img then I(o,it.img,x+(PCW-84)/2,y+10,84,84) end
     G.ut(o,it.name,x+14,y+PCH-38,PCW-28,28,#it.name>22 and 18 or 21,'l',WHT)
     if it.sub then T(o,it.sub,x+PCW-130,y+8,120,22,16,false,GRY) end
     if isEq then R(o,x,y+PCH-4,PCW,4,ACC,1);G.ut(o,'EQUIPPED',x+14,y+10,PCW-28,22,17,'l',ACC) end
     local ii=i
     H(o,o,'WZMPkCell'..k,x,y,PCW,PCH,function() st.idx=ii;pkEquip() end)
    end
   end
   local first=st.top*PC+1 local last=math.min(n,(st.top+PR)*PC)
   local by=gy+PR*(PCH+14)
   T(o,n>0 and (first..' - '..last..'  OF  '..n) or 'NOTHING TO PICK',-904,by+6,1808,26,20,false,GRY)
   G.tsAdd(o,-904,gy,PC*(PCW+7),PR*(PCH+14),PCH+14,false,function(d)
    local r st.top,st.idx,r=G.tsMove(st.top,st.idx,d,0,maxTop,PC,n) if r~=0 then pkBuild() end end)
   if st.top>0 then H(o,o,'WZMPkUp',794,gy-52,110,44,function() st.top=st.top-1;st.idx=math.max(1,st.idx-PC);pkBuild() end);T(o,'^ UP',794,gy-46,110,30,22,false,WHT) end
   if st.top<maxTop then H(o,o,'WZMPkDown',794,by,110,40,function() st.top=st.top+1;st.idx=math.min(n,st.idx+PC);pkBuild() end);T(o,'v DOWN',794,by+6,110,30,22,false,WHT) end
   G.uLegend(o,'A  EQUIP'..(sp.tabs and '      LB / RB  CLASS' or '')..'      B  BACK')
   G.navFocus.pk='WZMPkCell'..(st.idx-st.top*PC)
   G.pkRoot=o;menu:addElement(o)
  end
  pkEquip=function()
   local st=G.pk local sp=pkSpec() if not sp then return end
   local it=sp.items[st.idx] if not it then return end
   if G.insFlow then G.insFlow.ok=true if it.ref==sp.cur then G.pkClose() return end end   -- [insflow] the same gun: its attachments stay
   local ok,err=sp.equip(it)
   G.log[#G.log+1]='log:loadouts: '..st.kind..' '..tostring(st.slot)..' = '..tostring(it.ref)..(ok==false and (' error '..tostring(err)) or '')
   G.pkClose()
   if st.from then G.navFocus.lo=st.from end
  end
  function G.pkOpen(kind,slot,from)
   local menu=G.loFor if not menu or not G.loRoot or G.loAct then return end
   if kind=='streak' and isBR() then return end
   G.pk={kind=kind,slot=slot,tab=1,top=0,idx=1,from=from}
   local sp=pkSpec() if not sp then return end
   for i,it in ipairs(sp.items) do if it.ref==sp.cur then G.pk.idx=i end end
   if sp.tabs and kind=='weapon' then
    -- open on the class of the equipped weapon
    local cls=type(sp.cur)=='string' and (sp.cur:match('_(%a%a)_%w+$') or sp.cur:match('^t10_(%a%a)_'))   -- [bo6list]
    for i,t in ipairs(sp.tabs) do if t[1]==cls then G.pk.tab=i end end
    sp=pkSpec() G.pk.idx=1 for i,it in ipairs(sp.items) do if it.ref==sp.cur then G.pk.idx=i end end
   end
   G.pkFor=menu
   pkBuild()
   G.log[#G.log+1]='log:loadouts: picker '..kind..' '..tostring(slot)..' ('..#sp.items..' items)'
  end
  function G.pkEvent(k)
   local st=G.pk G.navShown=true
   if st.kind=='code' then return G.bcEvent(k) end   -- [buildcode]
   if k=='w' then k='U' elseif k=='W' then k='D' end   -- the mouse wheel (PC)
   if k=='B' then G.pkClose() if st.from then G.navFocus.lo=st.from end return end
   local sp=pkSpec() if not sp then G.pkClose() return end
   local n=#sp.items
   if (k=='L' or k=='R') and sp.tabs then local t=st.tab+(k=='L' and -1 or 1) if t<1 then t=#sp.tabs elseif t>#sp.tabs then t=1 end st.tab=t;st.idx=1;st.top=0;pkBuild() return end
   if k=='A' then pkEquip() return end
   if k=='Y' and st.kind=='weapon' then G.bcOpen(st.slot,st.from,true) return end
   if st.kind=='weapon' then
    local i=G.cardStep(k,st.idx,n,1,G.CR.n) if i and i~=st.idx then st.idx=i;pkBuild() end
    return
   end
   local d=(k=='<' and -1) or (k=='>' and 1) or (k=='U' and -PC) or (k=='D' and PC) or 0
   if d==0 or n==0 then return end
   local i=st.idx+d
   if i<1 or i>n then if k=='D' and math.floor((st.idx-1)/PC)<math.floor((n-1)/PC) then i=n else return end end
   st.idx=i;pkBuild()
  end
  ------------------------------------------------------------------------------------------------ LB / RB: main tabs
  -- PLAY (main menu) / WEAPONS (Gear Up + LOADOUTS) / OPERATORS / BARRACKS, one step left / right (no wrap). From
  -- WEAPONS the Gear Up menu is left first and the tab opens once the main menu is back (G.pcPendTab).
  function G.loLeave() local m=G.loFor local b=m and find(m,'MobileBackButton',0) if b then press(b) else pcall(LUI.FlowManager.RequestLeaveMenu,m) end end
  function G.pcGoTab(n,cur)
   if cur==2 then G.pcPendTab=n;G.loLeave() return end
   pcall(G.opClose);pcall(G.bkClose)
   local a=G.pcTabActs and G.pcTabActs[n] if a then pcall(a) end
   G.log[#G.log+1]='log:main tabs: '..tostring(cur)..' -> '..tostring(n)
  end
  function G.pcSwitch(k)
   local _,kind=G.navRoot()
   local cur=(kind=='hub' and 1) or (kind=='lo' and 2) or (kind=='op' and 3) or (kind=='bk' and #(G.pcTabActs or {1,2,3,4}))
   if not cur or G.loAct then return end
   local n=cur+(k=='R' and 1 or -1)
   if n<1 or n>#(G.pcTabActs or {1,2,3,4}) then return end
   G.pcGoTab(n,cur)
  end
  -- [insflow] the DMZ insured gun (Luka 2026-12-19: "you should not be brought to the normal loadout screen, instead directly into
  -- weapon select and after seletcion into the gunsmith"): STASH -> weapon select -> Gunsmith -> STASH. The LOADOUTS page is only
  -- there underneath (loadout 1, primary), never shown.
  function G.insTick(menu)
   local f=G.insFlow if not f then return end f.n=f.n+1
   if f.n>150 then f.step='leave' end   -- stuck (5 Hz on the phone): back to the stash
   if G.loRoot and not G.pkRoot then pcall(G.loRoot.SetAlpha,G.loRoot,0) end
   if f.step=='pick' then
    if G.loAct or not G.loRoot then return end
    if (G.loCur or 1)~=1 then G.loKeep=1;G.loAct={kind='lo',i=1,step=0};G.loCur=1 return end
    if f.smith then f.step='smith';f.n=0 return end   -- [gunmod] MODIFY: straight to the Gunsmith
    G.pkOpen('weapon',0,'WZMLoWeapon1') if G.pkRoot then f.step='sel';f.n=0 end
   elseif f.step=='sel' then f.n=0 if not G.pkRoot then f.step=f.ok and 'smith' or 'leave' end
   elseif f.step=='smith' then   -- the Gear Up takes the new gun over first
    if f.n<3 then return end
    local b=slot(menu,'PrimaryWeapon','GunsmithButton') if b then press(b);f.step='in';f.n=0 G.log[#G.log+1]='log:dmz insured: gunsmith' end
   elseif f.step=='in' then if f.out then f.step='leave' elseif f.n>40 then f.step='smith' f.n=3 f.r=(f.r or 0)+1 if f.r>3 then f.step='leave' end end   -- f.out: the Gunsmith was on top (loTick), so this is the way back
   end
   -- the new Gear Up is not ready for its back button in the first frames: asked again until the main menu is there (loTick
   -- clears insFlow then); after 60 tries the loadouts page is shown
   if f.step=='leave' then f.l=(f.l or 0)+1 if f.l%6==3 then G.pcPendTab=2 G.loLeave() end
    if f.l>60 then G.insFlow=nil G.pcPendTab=nil pcall(G.loRoot.SetAlpha,G.loRoot,1) end end
  end
  -- [section] the front end's loadout / operator stats group follows the side: CONDITIONS.UsingWZLoadouts (read by
  -- LOADOUT.GetLoadoutStatsGroup: 6 = Warzone, 3 = Multiplayer) answers WARZONE / MULTIPLAYER outside a match, so the
  -- main menu, Gear Up and our pages show the side's operator and loadouts. In a match: the game's own answer.
  function G.secCondTick()
   local C=rawget(_G,'CONDITIONS') if type(C)~='table' or type(C.UsingWZLoadouts)~='function' or C.UsingWZLoadouts==G.secWZFn then return end
   local orig=C._wzmOrigWZ or C.UsingWZLoadouts C._wzmOrigWZ=orig
   G.secWZFn=function(...)
    local sc=G.section and G.section()
    if sc then local ig=false pcall(function() ig=C.InGame() and true or false end) if not ig then return sc=='wz' end end
    return orig(...)
   end
   C.UsingWZLoadouts=G.secWZFn
   G.log[#G.log+1]='log:section: loadout group follows the side'
  end
  -- [section] the game's own Gear Up (GEAR UP card, mobile menu style): its mode dropdown is hidden and set to the side
  local function hubSecTick(top,name)
   local menu=top and top.menu
   if name~='MobileCustomizationHub' or not menu or (G.loRoot and G.loFor==menu) then if not (G.loAct and G.loAct.step==1) then G.hubSecFor=nil end return end
   local want=secBR() if want==nil then return end
   G.hubSecFor=menu
   local mode=dropdowns(menu)
   if isBR()~=want and not G.loAct and (menu._wzmSecN or 0)<4 then menu._wzmSecN=(menu._wzmSecN or 0)+1
    G.loKeep=nil;G.loKeepBR=nil;G.loAct={kind='mode',br=want,step=0} end
   if G.loAct then loActTick(menu) end
   if mode and not G.loAct then hide(mode:getParent() or mode,'losec') end   -- the whole dropdown (its frame too)
  end
  -- a saved skin that is not one of its operator's skins has no name, and the game's Gear Up then fails in
  -- BuildMobileGearUpButtonConfig (a script error, the whole UI starts again and lands on the main menu): the equipped
  -- operators get their default skin back, checked once per main menu (seen 2026-12-18: farah_western with skin 3082)
  function G.opSkinCheck()
   local O=rawget(_G,'OPERATOR') if not O then return end
   local ok,all=pcall(O.GetAllOperatorsDataTable,0) if not ok or type(all)~='table' then return end
   for _,g in ipairs({3,4,6,7}) do pcall(function()
    local c=PLAYER_DATA.IO(0,g).customizationSetup
    for side=0,1 do local ref=c.operators[side]:get()
     -- an operator the game does not list (the placeholder default_female_t10) fails the same way: the side's first one
     local known=#all<20 for _,op in ipairs(all) do if op.ref==ref then known=true break end end
     if not known then for _,op in ipairs(all) do if tonumber(op.superfaction)==side and type(op.defaultSkin)=='string' and op.defaultSkin~='' then
      G.log[#G.log+1]='log:operators: '..tostring(ref)..' is not an operator of this game, '..op.ref..' set (group '..g..', side '..side..')'
      c.operators[side]:set(op.ref) ref=op.ref break end end end
     for _,op in ipairs(all) do if op.ref==ref then
      local cur=tonumber(c.operatorCustomization[ref].skin:get()) or 0
      local ok2,sk=pcall(O.GetSkinsTableForOperator,op) local has,def=false,nil
      for _,x in ipairs(ok2 and type(sk)=='table' and sk or {}) do if tonumber(x.lootIndex)==cur then has=true end if x.ref==op.defaultSkin then def=tonumber(x.lootIndex) end end
      if cur~=0 and not has and def then c.operatorCustomization[ref].skin:set(def)
       G.log[#G.log+1]='log:operators: '..tostring(ref)..' had skin '..cur..' (not one of its own), default skin '..def..' set (group '..g..')' end
      break end end
    end end) end
  end
  function G.loTick(top,name)
   if name=='MainMenuMobile' or name=='MobileCustomizationHub' then pcall(G.dmzInsTick) end   -- [moremodes]
   if name=='MainMenuMobile' and top and top.menu and G.opSkinFor~=top.menu then G.opSkinFor=top.menu
    -- [bo6onoff] without the BO6 set its operators and skins are unknown: what is put in their place is not saved (defaultLua.lua store), so they are back with it
    -- [bo6safe] the same with the set on, until its operators are in the list (w452ui=2, the one UI reload): a BO6 operator would be replaced for good at every start
    local st=(rawget(_G,'ProjectWZMLocalCustomization') or {}).persistence local off=st and tostring(G.cfg and G.cfg.bo6_set or '')~='' and (tonumber(G.cfg.bo6_on)==0 or tonumber(G.cfg.w452ui)~=2)
    if off then st.restoring=true end pcall(G.opSkinCheck) if off then st.restoring=false end end
   pcall(G.secCondTick) pcall(G.bcTick) pcall(G.bcWaitTick) pcall(G.pvTick)
   if G.insFlow and G.insFlow.step=='in' and tostring(name):find('Gunsmith',1,true) then G.insFlow.out=true G.insFlow.n=0 end   -- [insflow]
   pcall(hubSecTick,top,name)
   -- (only once the PC hub is on this main menu: the frame hook can get here in the menu's first frame, before
   -- G.pcHub could build it, and the tab then opened on the old, closed hub: OPERATORS / BARRACKS from WEAPONS landed on PLAY)
   if name=='MainMenuMobile' and G.pcPendTab and G.pcFor and G.pcRoot and G.pcFor==(top and top.menu) then local t=G.pcPendTab G.pcPendTab=nil if t>1 then G.pcGoTab(t,1) end end
   if type(G.cfg)=='table' and G.cfg.menu_style=='mobile' then if G.loRoot then G.loClose();G.nfUnpinTag('lo') end G.loWant=nil return end
   local menu=top and top.menu
   if G.loRoot and G.loFor and not stackHas(G.loFor) then G.loClose() end
   if G.pkRoot and (G.pkFor~=G.loFor or not G.loRoot) then G.pkClose() end
   if name=='MobileCustomizationHub' and menu then
    if G.loWant then G.loWant=nil;G.loSticky=true;G.loKeep=nil;G.loKeepBR=nil if G.loFor~=menu then loBuild(menu) end
    elseif G.loSticky and G.loFor~=menu then
     -- back from a picker / the Gunsmith: the game made a new Gear Up; put our page on it, on the same mode and loadout
     loBuild(menu)
     if secBR()~=nil then G.loKeepBR=secBR() end   -- [section]
    if G.loKeepBR~=nil and isBR()~=G.loKeepBR then G.loAct={kind='mode',br=G.loKeepBR,step=0}
     elseif G.loKeep and G.loCur~=G.loKeep then G.loAct={kind='lo',i=G.loKeep,step=0};G.loCur=G.loKeep end
    end
    if G.loFor==menu and G.loRoot then
     loActTick(menu)
     loUpdate(menu)
     if G.insFlow then local ok,e=pcall(G.insTick,menu) if not ok then G.log[#G.log+1]='log:dmz insured error '..tostring(e) G.insFlow=nil pcall(G.loRoot.SetAlpha,G.loRoot,1) end end
    end
   elseif G.loRoot and G.loAct and G.loAct.step==1 then
    loActTick(G.loFor)   -- the dropdown list may sit on the menu stack
   elseif not G.loRoot and G.hubSecFor and G.loAct and G.loAct.step==1 and name~='MobileCustomizationHub' then
    loActTick(G.hubSecFor)   -- [section] the same for the game's own Gear Up
   end
   if G.opRoot and G.topName~='MainMenuMobile' then G.opClose() end
   if G.opPrevTick then pcall(G.opPrevTick) end
   -- the main menu's own "Please Wait" label (shown while models stream) would sit over the operator page
   if G.opRoot and G.opFor then local pw=G.opFor.PleaseWait if pw and pw.GetAlpha then if G.opPwA==nil and not pw._wzmPin and pw:GetAlpha()~=0 then G.opPwA=pw:GetAlpha() end G.nfHide(pw,'op') end end
   if name=='MainMenuMobile' then G.loSticky=nil if G.insFlow and not G.loWant then G.insFlow=nil end end
   if G.modF or not G.modBackT then pcall(G.modTick,name) end   -- [gunmod]
   -- a picker opened from BARRACKS: our page goes while it is up and comes back after it (armed once it is on top)
   if G.bkRoot and G.topName~='MainMenuMobile' then G.bkClose() if G.bkPicker then G.bkBack=true end end
   if G.bkBack and name=='MainMenuMobile' and menu then G.bkBack=nil;G.bkPicker=nil;G.bkOpen(menu) end
   pcall(G.ilTick,top,name)
   pcall(G.perkSync)
   pcall(G.laTick,name,menu)
  end

  ------------------------------------------------------------------------------------------------ IN-MATCH LOADOUT PICKER
  -- MobileIngameLoadoutSelection: the touch row at the bottom and the DEFAULT / CUSTOM tabs are hidden, a PC-like list is
  -- drawn at the top instead; the game's own loadout preview (weapons, equipment, perks) stays in the middle and follows
  -- the focused row (gain_focus on the hidden button), A / click equips (the hidden button's button_action).
  local IC,IR=3,5
  local function tap(e)
   local ok,x1,y1,x2,y2=pcall(function() return e:getRect() end)
   local rok,_,_,RW,RH=pcall(function() return LUI.primaryRoot:getRect() end)
   if ok and rok and x1 and RW and RW>0 then G.pending[#G.pending+1]=string.format('set:pad_touch=tap,%.4f,%.4f',(x1+x2)/2/RW,(y1+y2)/2/RH) end
  end
  function G.ilClose() local o=G.ilRoot;G.ilRoot=nil;G.ilFor=nil;G.ilSig=nil;G.ilFocused=nil;G.ilFocB=nil;G.navFocus.il=nil;if o then pcall(function() o:RemoveFromParent() end) end end
  -- [perkshare] on the loadouts page the shared perk set follows the selected loadout (per mode: each has its own sets)
  function G.perkSync()
   if not G.loRoot or get(function() return CONDITIONS.InGame() end) then G.pmLast=nil return end
   local i=G.loCur or 1 local key=tostring(get(function() return LOADOUT.GetLoadoutStatsGroup() end))..'/'..i
   if key~=G.pmLast then G.pmLast=key;G.perkMat(i) end
  end
  local function ilItems(menu)
   local g=find(menu,'Loadouts',3)
   local n=g and get(function() return g:GetNumColumns()*g:GetNumRows() end) or 0
   local L={}
   for k=0,math.min(n,IC*IR)-1 do local b=find(g,'MobileInGameLoadoutNameButton'..k,0)
    if b then local nm=U(texts(find(b,'LoadoutName',0))[1] or '') if nm~='' and K(nm)~='LOADOUTHEADER' then L[#L+1]={b=b,name=nm} end end end
   return L
  end
  local function ilIsCustom(L) for _,it in ipairs(L) do if K(it.name):match('^CUSTOMLOADOUT%d+$') then return true end end
   for i=1,NLO do local lo=loData(i) local n=lo and clean(get(function() return lo.name:get() end)) or '' if n~='' then for _,it in ipairs(L) do if K(it.name)==K(n) then return true end end end end
   return false end
  local function ilTab(menu,i)
   local t=find(menu,'tab'..(i-1),0) if not t then return end
   press(find(t,'OnClickGlow',0));tap(t)
   G.log[#G.log+1]='log:in-match loadouts: '..(i==2 and 'custom' or 'default')
  end
  -- one row of loadout cards at the bottom that scrolls left / right (like the OPERATORS row); the game's preview of the
  -- focused loadout stays in the middle. [ilnames] A card is the loadout's name only, no weapon picture (Luka 2026-12-23).
  local ICW,ICH,IV=278,88,6             -- card size, cards visible
  local function ilBuild(menu,L)
   local st=G.il or {idx=1,left=0} G.il=st
   local n=#L
   st.idx=math.max(1,math.min(st.idx or 1,math.max(1,n)))
   if st.idx-1<st.left then st.left=st.idx-1 elseif st.idx>st.left+IV then st.left=st.idx-IV end
   st.left=math.max(0,math.min(st.left,math.max(0,n-IV)))
   local old=G.ilRoot;G.ilRoot=nil if old then pcall(function() old:RemoveFromParent() end) end
   local o=LUI.UIElement.new();o.id='WZMInGameLoadouts';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
   G.navItems[o]={} local C=G.UC local PNL,DRK,WHT,GRY=C.card,C.bg,C.wh,C.gr   -- [ui2]
   local ry=322   -- the bar with the tabs; the cards start 14 lower
   R(o,-1600,ry-84,3200,600,DRK,0.94) R(o,-1600,ry-84,3200,4,ACC,1)
   G.ut(o,'LOADOUTS',-904,ry-62,300,34,28,'l',WHT)
   local custom=ilIsCustom(L)
   for i,t in ipairs({'DEFAULT','CUSTOM'}) do
    local sel=(i==2)==custom local x=-600+(i-1)*220
    T(o,t,x,ry-60,200,32,24,true,sel and WHT or GRY)
    if sel then R(o,x,ry-28,120,4,ACC,1) end
    local ii=i H(o,o,'WZMIlTab'..i,x,ry-72,200,52,function() st.idx=1;st.left=0;ilTab(menu,ii) end)
   end
   T(o,n>0 and (st.idx..' / '..n) or '',700,ry-58,236,28,22,false,GRY)
   local rx=-IV*(ICW+12)/2+6 ry=ry+14
   for k=1,IV do
    local i=st.left+k local it=L[i]
    if it then
     local x=rx+(k-1)*(ICW+12) local foc=(i==st.idx)
     R(o,x,ry,ICW,ICH,foc and C.btn or PNL,1)
     local s=math.min(24,math.max(15,math.floor(24*17/#it.name)))   -- 17 letters fill the card, a longer name gets smaller letters
     T(o,it.name,x+12,ry+(ICH-s*1.25)/2,ICW-24,s*1.25,s,false,WHT)
     local ii=i H(o,o,'WZMIlCell'..k,x,ry,ICW,ICH,function()
      if st.idx==ii then G.log[#G.log+1]='log:in-match loadouts: equip '..it.name;press(it.b) else st.idx=ii;ilBuild(menu,L) end end)
    end
   end
   if st.left>0 then H(o,o,'WZMIlLeft',-940,ry,56,ICH,function() st.left=st.left-1;if st.idx>st.left+IV then st.idx=st.left+IV end;ilBuild(menu,L) end);T(o,'<',-940,ry+ICH/2-24,56,48,44,false,WHT) end
   if st.left<n-IV then H(o,o,'WZMIlRight',884,ry,56,ICH,function() st.left=st.left+1;if st.idx<=st.left then st.idx=st.left+1 end;ilBuild(menu,L) end);T(o,'>',884,ry+ICH/2-24,56,48,44,false,WHT) end
   G.uLegend(o,'A  EQUIP      LEFT / RIGHT  LOADOUTS      LB / RB  DEFAULT / CUSTOM      B  BACK')
   backButton(o,690,ry-80,240,52)
   G.ilRoot=o;G.ilFor=menu;G.ilL=L
   G.navFocus.il='WZMIlCell'..(st.idx-st.left);G.ilFocused=nil
   menu:addElement(o)
  end
  -- controller: left / right walk the row (it scrolls), A equips the focused loadout
  local function ilEvent(k)
   local st=G.il local L=G.ilL or {} local n=#L
   if not st or n==0 then return end
   if k=='A' then local it=L[st.idx] if it then G.log[#G.log+1]='log:in-match loadouts: equip '..it.name;press(it.b) end return end
   local d=(k=='<' and -1) or (k=='>' and 1) or 0
   if d==0 then return end
   local i=st.idx+d if i<1 or i>n then return end
   st.idx=i;ilBuild(G.ilFor,L)
  end
  function G.ilTick(top,name)
   if type(G.cfg)=='table' and G.cfg.menu_style=='mobile' then if G.ilRoot then G.ilClose();G.nfUnpinTag('il') end return end
   do local SV=rawget(_G,'WZMSurvival') if type(SV)=='table' and SV.active and SV.active() then if G.ilRoot then G.ilClose() end return end end   -- [survival] no loadouts (wzmSurvival.lua leaves the game's menu)
   local menu=top and top.menu
   if G.ilRoot and (name~='MobileIngameLoadoutSelection' or G.ilFor~=menu) then G.ilClose() end
   if name~='MobileIngameLoadoutSelection' or not menu then return end
   local L=ilItems(menu)
   local sig={} for _,it in ipairs(L) do sig[#sig+1]=it.name end sig=table.concat(sig,'|')
   if #L>0 and (not G.ilRoot or sig~=G.ilSig) then if sig~=G.ilSig and G.ilSig then G.il={idx=1,left=0} end G.ilSig=sig;ilBuild(menu,L)
    G.log[#G.log+1]='log:in-match loadouts page ('..#L..' loadouts)' end
   for _,id in ipairs({'Loadouts','LoadoutsScrollbar','GamepadLegend'}) do hide(find(menu,id,2),'il') end
   local tabs=find(menu,'Tabs',2) if tabs then G.nfHide(tabs,'il') end   -- keeps input: the tabs only take touch
   -- the game's preview follows our focus
   local f=G.il and G.il.idx
   if f and L[f] then
    -- the one before loses the focus first; asked again a few ticks later (after DEFAULT / CUSTOM the game is still building its list)
    if G.ilFocused~=f then G.ilFocused=f;G.ilFocN=0 end G.ilFocN=(G.ilFocN or 0)+1
    if G.ilFocN==1 or G.ilFocN==4 then local b=L[f].b
     for _,it in ipairs(L) do if it.b==G.ilFocB and it.b~=b then pcall(function() it.b:processEvent({name='lose_focus',controller=0,target=it.b}) end) end end
     G.ilFocB=b;pcall(function() b:processEvent({name='gain_focus',controller=0,target=b,focusType=1}) end) end
   end
  end

  ------------------------------------------------------------------------------------------------ BARRACKS
  -- BARRACKS tab of the PC main menu: the player card (calling card + emblem, name, level) with CALLING CARD / EMBLEM
  -- (the game's own pickers; equipping is kept offline by defaultLua.lua, [game] calling_card / emblem) and the combat
  -- record. The game keeps stats online only (PLAYER_DATA group 0 stays 0 offline), so G.statTick below counts them
  -- from the scoreboard of each offline / LAN match ([stats] in wzm_settings.ini).
  local STATK={'matches','wins','losses','kills','deaths','assists','score','time','best'}
  local function cardImg(idx)
   idx=tonumber(idx) if not idx or idx<=0 then return nil end
   local c=get(function() return CallingCardUtils.FindPlayerCardGivenIndex(idx) end)
   if type(c)~='table' then return nil end
   local m=c.assetRef or c.ref if type(m)~='string' or m=='' or m=='none' then return nil end
   return m
  end
  local function emblemImg(idx)
   idx=tonumber(idx) if not idx or idx<=0 then return nil end
   local m=get(function() return EmblemEditorUtils.GetEmblemImageFromID(idx) end)
   if type(m)~='string' or m=='' or m=='ui_shared_transparent' then return nil end
   return m
  end
  local function fmtTime(s) s=math.floor(tonumber(s) or 0) local h=math.floor(s/3600) local m=math.floor((s%3600)/60) if h>0 then return h..'H '..m..'M' end return m..'M' end
  local function ratio(a,b) a=tonumber(a) or 0 b=tonumber(b) or 0 if b<=0 then return string.format('%.2f',a) end return string.format('%.2f',a/b) end
  function G.bkClose() local o=G.bkRoot;G.bkRoot=nil;G.bkFor=nil;G.navFocus.bk=nil;if o then pcall(function() o:RemoveFromParent() end) if G.pcRoot and not G.opRoot then pcall(G.pcRoot.SetAlpha,G.pcRoot,1) end end end
  function G.bkOpen(menu)
   if not menu then return end
   pcall(G.playClose);pcall(G.lanClose);pcall(G.opClose);G.bkClose()
   local lab=rawget(_G,'ProjectWZMLocalCustomization') lab=type(lab)=='table' and lab or {}
   local cfg=type(G.cfg)=='table' and G.cfg or {}
   local o=LUI.UIButton.new();o.id='WZMBarracks';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0) G.rootTap(o)
   G.navItems[o]={}
   local C=G.UC local PNL,DRK,WHT,GRY=C.card,C.bg,C.wh,C.gr   -- [ui2]
   R(o,-1600,-540,3200,1080,DRK,1)
   tabBar(o,4)
   -- player card
   G.uhead(o,'PLAYER CARD',-904,-420,600)
   R(o,-904,-384,600,150,PNL,1)
   I(o,cardImg(lab.callingCard),-904,-384,600,150)
   I(o,emblemImg(lab.emblem),-894,-374,130,130)
   local nm=tostring(G.pname or '') if nm=='' then nm=tostring(cfg.player_name or '') end
   if nm=='' then pcall(function() local g=tostring(Lobby.GetLocalPlayerDataSource(0).gamertag:GetValue(0) or '') if not g:find('xhash',1,true) and g:sub(1,1)~='@' then nm=g:gsub('%(.*$','') end end) end   -- Android without a launcher name: the game's own name
   local name=U(nm)
   G.ut(o,name,-904,-216,600,44,36,'l',WHT)
   local lvl=get(function() return PROGRESSION.GetPlayerDisplayLevel(0) end)
   T(o,'LEVEL '..tostring(lvl or 1),-904,-168,600,26,21,true,GRY)
   local function btn(id,y,title,sub,act)
    R(o,-904,y,600,84,C.btn,1)
    G.ut(o,title,-884,y+14,560,30,25,'l',WHT);G.ut(o,sub,-884,y+50,560,22,17,'l',GRY)
    H(o,o,id,-904,y,600,84,act)
   end
   btn('WZMBkCard',-120,'CALLING CARD','CHOOSE THE BANNER OTHER PLAYERS SEE',function() G.bkPicker=true;pcall(LUI.FlowManager.RequestAddMenu,'MobilePlayerCardSelectMenu',true,0,false,{}) end)
   btn('WZMBkEmblem',-26,'EMBLEM','CHOOSE THE BADGE ON YOUR PLAYER CARD',function() G.bkPicker=true;pcall(LUI.FlowManager.RequestAddMenu,'MobileEmblemSelectMenu',true,0,false,{}) end)
   -- combat record
   G.uhead(o,'COMBAT RECORD',-264,-420,1168)
   local s={} for _,k in ipairs(STATK) do s[k]=math.floor(tonumber(cfg['stat_'..k]) or 0) end
   local tiles={
    {'MATCHES',tostring(s.matches)},{'WINS',tostring(s.wins)},{'LOSSES',tostring(s.losses)},{'W/L RATIO',ratio(s.wins,s.losses)},
    {'KILLS',tostring(s.kills)},{'DEATHS',tostring(s.deaths)},{'K/D RATIO',ratio(s.kills,s.deaths)},{'ASSISTS',tostring(s.assists)},
    {'SCORE',tostring(s.score)},{'SCORE / MIN',s.time>0 and tostring(math.floor(s.score/(s.time/60)+0.5)) or '0'},{'MOST KILLS (MATCH)',tostring(s.best)},{'TIME PLAYED',fmtTime(s.time)}}
   for i,t in ipairs(tiles) do
    local c=(i-1)%4 local r=math.floor((i-1)/4)
    local x=-264+c*294 local y=-384+r*156
    R(o,x,y,286,148,PNL,1)
    G.ut(o,t[1],x+20,y+16,250,24,19,'l',GRY)
    G.ut(o,t[2],x+20,y+60,250,56,46,'l',WHT)
   end
   T(o,'COUNTED FROM YOUR OFFLINE AND LAN MATCHES ON THIS '..(cfg.platform=='android' and 'DEVICE' or 'PC'),-264,92,1168,24,18,true,GRY)
   G.uLegend(o,'A  SELECT      LB / RB  TABS')
   G.navFocus.bk=G.navFocus.bk or 'WZMBkCard'
   G.bkRoot=o;G.bkFor=menu;menu:addElement(o)
   if G.pcRoot then pcall(G.pcRoot.SetAlpha,G.pcRoot,0) end   -- the main menu is not drawn under the (see-through) page
  end
  -- the combat record: in a match, the local player's scoreboard row (found by name) is added to the totals saved
  -- before the match and sent every ~2 s; a win / loss is counted once the end-of-match screens show the team scores
  function G.statTick(cfg,name)
   if type(cfg)~='table' then return end
   local inMatch=false pcall(function() inMatch=CONDITIONS.InGame() and true or false end)
   if not inMatch then G.st=nil return end
   local st=G.st if not st then st={tick=0,sent={}} G.st=st end
   st.tick=st.tick+1
   -- the scoreboard natives crash when the scoreboard isn't up (while loading, after the match): only read it while
   -- the match runs (inGame.MP.match.matchOver false); when it turns true the result comes from the team scores
   if st.tick<40 then return end
   local over=get(function() local d=DataSources.inGame d=d and d.MP d=d and d.match d=d and d.matchOver if d then return d:GetValue(0) end end)
   if over~=st.lastOver then st.lastOver=over;G.log[#G.log+1]='log:combat record: matchOver '..tostring(over)..(st.me and ' (counting)' or '') end
   if over==true then
    if st.me and not st.ended then
     st.ended=true;st.final=true
     local f=tonumber(get(function() return DataSources.inGame.MP.match.teamScoreFriendly:GetValue(0) end))
     local e=tonumber(get(function() return DataSources.inGame.MP.match.teamScoreEnemy:GetValue(0) end))
     if f and e and f~=e then st.result=(f>e) and 'win' or 'loss' end
     G.log[#G.log+1]='log:combat record: match over, '..tostring(st.result or 'no result')..' ('..tostring(f)..' - '..tostring(e)..')'
    end
    if not st.final then return end
   elseif over~=false then return end
   local teams=tonumber(get(function() return DataSources.inGame.player.activeTeamCount:GetValue(0) end))
   if not st.final and (not teams or teams<1) then return end
   if not st.base then
    st.base={} for _,k in ipairs(STATK) do st.base[k]=math.max(0,math.floor(tonumber(cfg['stat_'..k]) or 0)) end
    st.start=os.time()
   end
   if st.tick%10~=1 and not st.final then return end
   local me
   -- who "me" is on the scoreboard: the launcher name, and the game's own name for the local player (Android without a
   -- launcher name: "androidUser(<id>/<device>)", the same text as the scoreboard row); a row "name(...)" also matches "name"
   if not st.names then
    local n={}
    local function add(s) s=string.lower(tostring(s or '')) if s~='' and s~='nil' then n[s]=true end end
    add(G.pname);add(cfg.player_name)
    pcall(function() add(Lobby.GetLocalPlayerDataSource(0).gamertag:GetValue(0)) end)
    if next(n) then st.names=n end
   end
   if st.names and not st.final then
    local nm=st.names
    local function team(t)
     for r=1,24 do local ok,v=pcall(GameX.GetPlayerScoreInfoAtRankForGameMode,t,r,0)
      if not ok or type(v)~='table' then return nil end
      local s=string.lower(tostring(v.name))
      if nm[s] or nm[(s:gsub('%(.*$',''))] then return v end
     end
    end
    if st.myTeam then me=team(st.myTeam) end
    -- the local player's team first: activeTeamCount can be lower than the team number (Android TDM against bots only:
    -- 1 active team, the player on team 2), so the scan below goes to at least team 3
    if not me then local ok,t=pcall(Lobby.GetLocalClientTeam,0) t=ok and tonumber(t) if t and t>=0 and t<=64 then me=team(t) if me then st.myTeam=t end end end
    if not me then
     local tt=tonumber(get(function() return DataSources.inGame.player.totalTeamCount:GetValue(0) end)) or 0
     for t=0,math.min(math.max(teams or 0,tt,3),64) do me=team(t) if me then st.myTeam=t break end end
    end
   end
   if me then st.me={kills=math.floor(tonumber(me.kills) or 0),deaths=math.floor(tonumber(me.deaths) or 0),assists=math.floor(tonumber(me.assists) or 0),score=math.floor(tonumber(me.score) or 0)} end
   if not st.me then return end
   if st.final and st.finalSent then return end
   if st.final then st.finalSent=true end
   local b,c=st.base,st.me
   local tot={matches=b.matches+1,wins=b.wins+(st.result=='win' and 1 or 0),losses=b.losses+(st.result=='loss' and 1 or 0),
    kills=b.kills+c.kills,deaths=b.deaths+c.deaths,assists=b.assists+c.assists,score=b.score+c.score,
    time=b.time+math.max(0,os.time()-st.start),best=math.max(b.best,c.kills)}
   -- time played alone is saved every 30 s (each save rewrites the settings file; on Android it also resends the settings to Lua)
   local timeOnly=true for _,k in ipairs(STATK) do if k~='time' and st.sent[k]~=tot[k] then timeOnly=false end end
   if timeOnly and not st.final and st.sent.time and tot.time-st.sent.time<30 then return end
   for _,k in ipairs(STATK) do if st.sent[k]~=tot[k] then st.sent[k]=tot[k];G.pending[#G.pending+1]='set:stat_'..k..'='..tot[k] end end
  end

  ------------------------------------------------------------------------------------------------ ONLINE
  -- ONLINE (bottom left of the PC main menu, above START MATCH): only asks HOST or JOIN BY IP, over the home network or the
  -- internet. HOST = G.lanHost (the game's private party + xstartlobby) and shows this PC's address (cfg.lan_my_ip);
  -- START MATCH then starts the match for everyone (G.lanStart). JOIN BY IP = a keypad for the address; CONNECT sends
  -- lan:ip=<ip> (runtime/lab_offline.c: the search's getinfo also goes straight to that address, shims_io.c) and searches
  -- until the host answers, then joins it. Both send lan:online=1: internet players may then be answered (shims_io.c).
  G.la=G.la or {mode='ask'}
  function G.laClose() local o=G.laRoot;G.laRoot=nil;G.navFocus.la=nil;if o then pcall(function() o:RemoveFromParent() end) end end
  local function laValid(ip) local a,b,c,d=tostring(ip or ''):match('^(%d+)%.(%d+)%.(%d+)%.(%d+)$') return a and tonumber(a)<256 and tonumber(b)<256 and tonumber(c)<256 and tonumber(d)<256 end
  -- [kick] (2026-12-10) ONLINE while hosting: the lobby on the right, MAX PLAYERS (< >) and KICK for each other player
  function G.laSetMax(v)
   v=math.max(2,math.min(12,math.floor(tonumber(v) or 12)))
   if type(G.cfg)=='table' then G.cfg.lobby_max_players=v end
   G.pending[#G.pending+1]='set:lobby_max_players='..v G.lobbyMaxAt=os.time()
   G.log[#G.log+1]='log:lobby: max players '..v
   if G.la.menu then G.laOpen(G.la.menu) end
  end
  function G.laKick(m)
   if G.lobbyKick(m,'KICK pressed') then G.la.status='REMOVED '..string.upper(tostring(m.name))..' FROM THE LOBBY.' end
   G.navFocus.la='WZMLaMaxDn'
   if G.la.menu then G.laOpen(G.la.menu) end
  end
  function G.laLobbyPanel(o)
   local humans={} pcall(function() humans=G.lobbyScan() end)
   if #humans==0 then humans={{name=tostring(G.pname or 'YOU'),idx=0,me=true}} end
   local mx=G.lobbyMax()
   R(o,480,-330,440,660,DRK,0.97);R(o,480,-330,440,5,ACC,1)
   T(o,'LOBBY',505,-300,200,44,40,true,WHT)
   T(o,#humans..' / '..mx..' PLAYERS',690,-290,205,30,22,false,#humans>=mx and ACC or GRY)
   T(o,'MAX PLAYERS',505,-236,390,24,20,true,GRY)
   R(o,505,-205,90,70,PNL,0.95);T(o,'<',505,-193,90,44,40,false,WHT)
   H(o,o,'WZMLaMaxDn',505,-205,90,70,function() G.laSetMax(mx-1) end)
   R(o,600,-205,200,70,PNL,0.6);T(o,tostring(mx),600,-193,200,44,40,false,ACC)
   R(o,805,-205,90,70,PNL,0.95);T(o,'>',805,-193,90,44,40,false,WHT)
   H(o,o,'WZMLaMaxUp',805,-205,90,70,function() G.laSetMax(mx+1) end)
   T(o,'MORE PLAYERS: THE LAST TO JOIN ARE REMOVED',505,-124,390,22,15,true,GRY)
   for i,m in ipairs(humans) do if i>7 then break end
    local y=-86+(i-1)*58
    R(o,505,y,390,52,PNL,0.88)
    if m.idx==0 then R(o,505,y,6,52,ACC,1) end
    T(o,string.upper(tostring(m.name)),522,y+11,255,30,24,true,WHT)
    if m.idx==0 then T(o,'HOST',785,y+14,104,26,18,false,ACC)
    elseif m.me then T(o,'YOU',785,y+14,104,26,18,false,GRY)
    else
     R(o,785,y+4,104,44,ACC,1);T(o,'KICK',785,y+11,104,30,24,false,DRK)
     local mm=m H(o,o,'WZMLaKick'..i,785,y+4,104,44,function() G.laKick(mm) end)
    end
   end
  end
  function G.laOpen(menu,mode)
   if not menu then return end
   pcall(G.playClose);pcall(G.lanClose);pcall(G.opClose);pcall(G.bkClose)
   local st=G.la st.menu=menu if mode then st.mode=mode end
   local cfg=type(G.cfg)=='table' and G.cfg or {}
   if st.ip==nil then st.ip=tostring(cfg.lan_last_ip or '') end
   local keep=G.navFocus.la
   G.laClose()
   local o=LUI.UIButton.new();o.id='WZMLanGame';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0) G.rootTap(o)
   G.navItems[o]={}
   R(o,-1200,-540,2400,1080,0,0.85)
   R(o,-460,-330,920,660,DRK,0.97);R(o,-460,-330,920,5,ACC,1)
   T(o,'ONLINE',-420,-300,600,44,40,true,WHT)
   if st.mode=='net' then G.laNetPage(o,menu,st,cfg)
   elseif st.mode=='pw' then G.laPwPage(o,menu,st,cfg)
   elseif st.mode=='ip' then
    T(o,'TYPE THE HOST\'S IP ADDRESS',-420,-246,840,26,20,true,GRY)
    R(o,-420,-205,840,90,PNL,1)
    T(o,st.ip~='' and st.ip or '_',-400,-190,800,60,54,true,st.ip~='' and WHT or GRY)
    local keys={'1','2','3','4','5','6','7','8','9','.','0','DEL'}
    for i,k in ipairs(keys) do
     local c=(i-1)%3 local r=math.floor((i-1)/3)
     local x=-420+c*195 local y=-95+r*90
     R(o,x,y,185,80,PNL,0.95)
     T(o,k,x,y+18,185,44,40,false,WHT)
     local key=k
     H(o,o,'WZMLaKey'..i,x,y,185,80,function()
      G.navFocus.la='WZMLaKey'..i
      if key=='DEL' then st.ip=st.ip:sub(1,-2) elseif #st.ip<15 then st.ip=st.ip..key end
      st.status=nil;G.laOpen(menu)
     end)
    end
    R(o,180,-95,240,170,ACC,1);T(o,'CONNECT',180,-30,240,40,34,false,DRK)
    H(o,o,'WZMLaConnect',180,-95,240,170,function()
     if not laValid(st.ip) then st.status='THAT IS NOT AN IP ADDRESS (FOR EXAMPLE 192.168.178.42).';G.laOpen(menu) return end
     if G.bo6Wait('JOIN') then st.status=G.BO6W;G.laOpen(menu) return end   -- [bo6again]
     G.pending[#G.pending+1]='lan:online=1';G.pending[#G.pending+1]='lan:ip='..st.ip;G.pending[#G.pending+1]='lan:poll=1'
     st.joining={t=0,ip=st.ip};st.status='LOOKING FOR A GAME AT '..st.ip..'...'
     G.log[#G.log+1]='log:online: join by ip '..st.ip
     G.laOpen(menu)
    end)
    R(o,180,85,240,80,PNL,0.95);T(o,'BACK',180,104,240,40,34,false,WHT)
    H(o,o,'WZMLaBack',180,85,240,80,function() st.mode='ask';st.status=nil;st.joining=nil;G.laOpen(menu) end)
    G.navFocus.la=keep and keep:find('WZMLa') and keep or (laValid(st.ip) and 'WZMLaConnect' or 'WZMLaKey1')
   else
    T(o,'HOST A GAME, OR JOIN ONE BY ITS IP ADDRESS',-420,-246,840,26,20,true,GRY)
    local hosting=G.lan.hosting
    local guest=G.lobbyNow and G.lobbyNow.role=='guest'   -- [lobby] in someone else's lobby: LEAVE LOBBY
    R(o,-420,-195,410,220,PNL,0.95);R(o,-420,-195,6,220,ACC,1)
    T(o,guest and 'LEAVE LOBBY' or (hosting and 'STOP HOSTING' or 'HOST'),-395,-160,370,50,46,true,WHT)
    T(o,guest and ('LEAVE '..string.upper(tostring(G.lobbyNow.host or 'THE HOST'))..'\'S LOBBY') or (hosting and 'CLOSE YOUR GAME' or 'OTHER PLAYERS JOIN YOU'),-395,-100,370,24,20,true,GRY)
    H(o,o,'WZMLaHost',-420,-195,410,220,function()
     -- (2026-12-07) one tap could HOST and then STOP HOSTING at once: the page is rebuilt with STOP HOSTING on the same
     -- spot and the same touch pressed it too (A15 log: "host started", "lobby closed" 0.3 s later, five times).
     -- A second press within about a second of the last one is ignored (5 ticks = 1 s; os.time lets it through if ticks stall).
     local okT,tnow=pcall(os.time)
     if G.laHostN and (G.scN or 0)-G.laHostN<5 and not (okT and G.laHostT and tnow-G.laHostT>=2) then
      G.log[#G.log+1]='log:online: host button pressed again within 1 s: ignored' return
     end
     G.laHostN=G.scN or 0 G.laHostT=okT and tnow or nil
     if guest and not G.lan.hosting then G.lanStop();st.status='YOU LEFT THE LOBBY.'
     elseif G.lan.hosting then G.lanStop();G.pending[#G.pending+1]='lan:online=0';st.status='YOUR GAME IS CLOSED.'
     elseif G.bo6Wait('HOST') then st.status=G.BO6W   -- [bo6again]
     else G.pending[#G.pending+1]='lan:online=1';G.lanHost();st.status=nil end
     G.laOpen(menu)
    end)
    R(o,10,-195,410,220,PNL,0.95);R(o,10,-195,6,220,ACC,1)
    T(o,'JOIN BY IP',35,-160,370,50,46,true,WHT)
    T(o,'TYPE THE HOST\'S ADDRESS',35,-100,370,24,20,true,GRY)
    H(o,o,'WZMLaJoin',10,-195,410,220,function() st.mode='ip';st.status=nil;G.navFocus.la=nil;G.laOpen(menu) end)
    local net=cfg.net_p2p~=nil   -- [browser] the internet server browser (runtime/wzmnet.c; PC only for now)
    if hosting and net and tonumber(cfg.net_p2p)==1 then
     local name=string.upper(tostring(G.pname or cfg.player_name or ''))
     T(o,(tonumber(cfg.net_brokers) or 0)>0 and ('HOSTING  |  LISTED UNDER INTERNET GAMES'..(name~='' and (' AS '..name) or '')) or 'HOSTING  |  CONNECTING TO THE GAME LIST...',-420,50,840,36,30,true,ACC)
     T(o,'OTHER PLAYERS FIND YOUR GAME UNDER ONLINE > INTERNET GAMES. MOST OF THE TIME',-420,96,840,22,18,true,GRY)
     T(o,'NO PORT FORWARDING IS NEEDED (IF IT FAILS: FORWARD UDP 26100 TO THIS PC).',-420,124,840,22,18,true,GRY)
     T(o,G.laPwNow(cfg)~='' and 'PRIVATE: THEY NEED THE PASSWORD BELOW, ALSO ON THE SAME NETWORK.' or 'ON THE SAME NETWORK THEY FIND YOU THERE TOO, OR JOIN BY IP: '..tostring(cfg.net_vip or ''),-420,152,840,22,18,true,GRY)
     T(o,'PRESS START MATCH WHEN EVERYONE IS IN THE LOBBY.',-420,190,840,22,18,true,GRY)
    elseif hosting then
     local ip=tostring(cfg.lan_my_ip or '')
     T(o,'HOSTING  |  HOME NETWORK IP: '..(ip~='' and ip or 'UNKNOWN'),-420,50,840,36,30,true,ACC)
     T(o,'ON YOUR HOME NETWORK THE OTHERS PICK JOIN BY IP AND TYPE THIS IN.',-420,96,840,22,18,true,GRY)
     T(o,'OVER THE INTERNET THEY TYPE YOUR PUBLIC IP; FORWARD UDP 3074 AND 26016-26025',-420,124,840,22,18,true,GRY)
     T(o,'ON YOUR ROUTER TO THIS PC (OR ALL USE A VPN LIKE TAILSCALE OR RADMIN VPN).',-420,152,840,22,18,true,GRY)
     T(o,'PRESS START MATCH WHEN EVERYONE IS IN THE LOBBY.',-420,190,840,22,18,true,GRY)
    elseif net then
     R(o,-420,40,840,150,PNL,0.95);R(o,-420,40,6,150,ACC,1)
     T(o,'INTERNET GAMES',-395,62,600,50,46,true,WHT)
     T(o,tonumber(cfg.net_p2p)==1 and 'FIND A GAME AND JOIN IT, NO IP ADDRESS NEEDED' or (tonumber(cfg.net_p2p_next)==1 and 'ON FROM THE NEXT START: RESTART THE GAME' or 'OFF: PRESS TO TURN IT ON (NEEDS A RESTART)'),-395,122,800,24,20,true,GRY)
     H(o,o,'WZMLaNet',-420,40,840,150,function() st.mode='net';st.status=nil;G.navFocus.la=nil;G.laOpen(menu) end)
    end
    -- [private] a password for the own internet game, before or while hosting (runtime/wzmnet.c lan:net_pw=)
    local pwRow=net and tonumber(cfg.net_p2p)==1 and not guest
    if pwRow then
     local pw=G.laPwNow(cfg)
     R(o,-420,214,840,46,PNL,0.95);R(o,-420,214,6,46,pw~='' and ACC or GRY,1)
     T(o,pw~='' and ('PRIVATE GAME  |  PASSWORD: '..pw) or 'PRIVATE GAME: OFF, ANYONE CAN JOIN',-395,224,540,28,24,true,pw~='' and WHT or GRY)
     T(o,pw~='' and 'CHANGE' or 'SET A PASSWORD',200,224,200,28,24,false,ACC)
     H(o,o,'WZMLaPw',-420,214,840,46,function() st.mode='pw';st.pwFor=nil;st.pw=pw;st.status=nil;G.navFocus.la=nil;G.laOpen(menu) end)
    end
    if hosting then pcall(G.laLobbyPanel,o) end   -- [kick]
    G.navFocus.la=keep and (keep=='WZMLaHost' or keep=='WZMLaJoin' or (keep=='WZMLaPw' and pwRow) or (keep=='WZMLaNet' and net and not hosting) or (hosting and (keep=='WZMLaMaxDn' or keep=='WZMLaMaxUp' or keep:find('^WZMLaKick')))) and keep or 'WZMLaHost'
   end
   if st.status then T(o,st.status,-420,266,840,24,20,true,WHT) end
   T(o,'A  SELECT        B  BACK',-420,300,840,22,16,true,GRY)
   backButton(o)
   G.laRoot=o;menu:addElement(o)
  end
  -- [browser] ONLINE > INTERNET GAMES: the game list from public MQTT brokers (runtime/wzmnet.c, cfg.net_games). Picking a
  -- game asks its host over the broker (lan:net_join=<id>); both sides punch a path; once cfg.net_join is 'connected' the
  -- normal JOIN BY IP flow runs with the host's 10.77 address. Hosting in internet mode lists the game (lan:net_host=...).
  -- [ping] (2026-12-13) green / yellow / red like the game's own connection bars
  function G.pingColor(ms) return ms<80 and 0x78e678 or ms<150 and 0xffd25a or 0xff6e6e end
  local function laNetGames(cfg)
   local l,other={},0 for _,g in ipairs(type(cfg.net_games)=='table' and cfg.net_games or {}) do if type(g)=='table' and g.id then
    local f=G.secFits(g.sec) if f==nil then f=G.secNetFits(g.map) end   -- [section] the host's side (wz / mp / dmz), else its map
    if f then l[#l+1]=g else other=other+1 G.netHid=G.netHid or {} if not G.netHid[g.id] then G.netHid[g.id]=true G.log[#G.log+1]='log:online: hidden: '..tostring(g.name)..' (side '..tostring(g.sec~='' and g.sec or g.map)..', ours '..tostring(G.secNow())..')' end end end end
   table.sort(l,function(x,y) if (x.st=='lobby')~=(y.st=='lobby') then return x.st=='lobby' end return tostring(x.name)<tostring(y.name) end)
   return l,other
  end
  -- [private] (2026-12-20) the password keypad: for the own game (st.pwFor nil) or for a listed game that needs one
  -- (st.pwFor={id,name}). 4 to 12 of A-Z 0-9; the same keypad for mouse, touch and controller. Never written to the log.
  function G.laPwNow(cfg)   -- the password just set, until the game's own copy (cfg, refreshed a moment later) has it
   local v,w=tostring(cfg.net_pw or ''),G.la.pwWant if w==v then G.la.pwWant=nil end return w or v
  end
  function G.laNetJoin(gid,gname,pw)
   local st=G.la if G.bo6Wait('JOIN') then st.status=G.BO6W return end   -- [bo6again]
   if G.lan.hosting then G.lanStop();G.pending[#G.pending+1]='lan:net_host=0' end
   G.pending[#G.pending+1]='lan:lobby_area=0' G.pending[#G.pending+1]='lan:net_join='..gid..(pw and ('|'..pw) or '');st.net={id=gid,name=gname,t=0,pw=pw and true or nil};st.status='ASKING '..string.upper(gname)..'...'
   G.log[#G.log+1]='log:online: internet join '..gname..' ('..gid..')'..(pw and ' with a password' or '')
  end
  function G.laPwPage(o,menu,st,cfg)
   local join=st.pwFor st.pw=tostring(st.pw or '')
   T(o,join and ('PASSWORD FOR '..string.upper(tostring(join.name))..'\'S GAME') or 'PASSWORD FOR YOUR INTERNET GAME',-420,-246,840,26,20,true,GRY)
   R(o,-420,-205,840,80,PNL,1)
   T(o,st.pw~='' and st.pw or '_',-400,-192,800,56,50,true,st.pw~='' and WHT or GRY)
   T(o,'4 TO 12 LETTERS AND DIGITS',100,-180,300,24,18,true,GRY)
   local keys='1234567890ABCDEFGHIJKLMNOPQRSTUVWXYZ'
   local function key(id,label,x,y,w,fn,c,tc)
    R(o,x,y,w,62,c or PNL,c and 1 or 0.95);T(o,label,x,y+13,w,36,32,false,tc or WHT)
    H(o,o,id,x,y,w,62,function() G.navFocus.la=id;st.status=nil;fn();G.laOpen(menu) end)
   end
   for i=1,#keys do
    local k=keys:sub(i,i)
    key('WZMLaKey'..i,k,-420+((i-1)%10)*84,-112+math.floor((i-1)/10)*68,80,function() if #st.pw<12 then st.pw=st.pw..k end end)
   end
   key('WZMLaKeyDel','DELETE',84,92,332,function() st.pw=st.pw:sub(1,-2) end)
   key('WZMLaPwOk',join and 'JOIN' or 'SAVE',-420,180,272,function()
    if #st.pw<4 then st.status='THE PASSWORD NEEDS AT LEAST 4 LETTERS OR DIGITS.' return end
    local pw=st.pw st.pw='' G.navFocus.la=nil
    if join then st.mode='net';st.pwFor=nil;G.laNetJoin(join.id,join.name,pw)
    else st.mode='ask';st.pwWant=pw;G.pending[#G.pending+1]='lan:net_pw='..pw;G.navFocus.la='WZMLaPw'
     st.status=G.lan.hosting and 'YOUR GAME IS PRIVATE NOW. TELL YOUR FRIENDS THE PASSWORD.' or 'PASSWORD SET. PRESS HOST, THEN TELL YOUR FRIENDS THE PASSWORD.' end
   end,ACC,DRK)
   if not join then key('WZMLaPwOff','NO PASSWORD',-136,180,272,function()
     st.mode='ask';st.pw='';st.pwWant='';G.pending[#G.pending+1]='lan:net_pw=';G.navFocus.la='WZMLaPw';st.status='ANYONE CAN JOIN YOUR GAME.' end) end
   key('WZMLaPwBack','BACK',148,180,268,function() st.mode=join and 'net' or 'ask';st.pwFor=nil;st.pw='';G.navFocus.la=(not join) and 'WZMLaPw' or nil end)
   local f=G.navFocus.la
   if not (f and (f:find('^WZMLaKey') or f:find('^WZMLaPw'))) or (f=='WZMLaPwOff' and join) or f=='WZMLaPw' then G.navFocus.la='WZMLaKey11' end
  end
  function G.laNetPage(o,menu,st,cfg)
   local on=tonumber(cfg.net_p2p)==1
   T(o,'INTERNET GAMES',-420,-246,840,26,20,true,GRY)
   if not on then
    local next=tonumber(cfg.net_p2p_next)==1
    T(o,next and 'INTERNET PLAY IS ON FROM THE NEXT START.' or 'INTERNET PLAY IS OFF.',-420,-190,840,40,34,true,WHT)
    T(o,next and 'CLOSE THE GAME AND START IT AGAIN, THEN COME BACK HERE.' or 'TURN IT ON, THEN RESTART THE GAME. IT LISTS YOUR HOSTED GAMES ONLINE AND FINDS',-420,-130,840,22,18,true,GRY)
    if not next then T(o,'THE OTHERS\' GAMES (PC AND PHONE). ON THE SAME WIFI PLAYERS WITH IT ON FIND EACH OTHER;',-420,-102,840,22,18,true,GRY)
     T(o,'PLAYERS WITH IT OFF CAN\'T JOIN YOU, AND YOU CAN\'T JOIN THEM.',-420,-74,840,22,18,true,GRY) end
    R(o,-420,-10,410,100,ACC,1);T(o,next and 'TURN IT OFF AGAIN' or 'TURN ON',-420,20,410,40,34,false,DRK)
    H(o,o,'WZMLaNetOn',-420,-10,410,100,function() G.pending[#G.pending+1]='lan:net_p2p='..(next and 0 or 1);cfg.net_p2p_next=next and 0 or 1;st.status=next and 'INTERNET PLAY STAYS OFF.' or 'RESTART THE GAME TO GO ONLINE.';G.laOpen(menu) end)
    R(o,10,-10,410,100,PNL,0.95);T(o,'BACK',10,20,410,40,34,false,WHT)
    H(o,o,'WZMLaNetBack',10,-10,410,100,function() st.mode='ask';st.status=nil;G.laOpen(menu) end)
    G.navFocus.la=G.navFocus.la=='WZMLaNetBack' and 'WZMLaNetBack' or 'WZMLaNetOn'
    return
   end
   local games,other=laNetGames(cfg)
   local up=(tonumber(cfg.net_brokers) or 0)>0
   local sname=G.section() and (' ('..G.secName(G.section())..')') or ''
   T(o,not up and 'CONNECTING TO THE GAME LIST...' or ((#games==0 and ('NO GAMES RIGHT NOW'..sname..'. HOST ONE, OR WAIT A MOMENT.') or (#games..(#games==1 and ' GAME' or ' GAMES')..sname))..(other>0 and ('  |  '..other..' IN OTHER MODES') or '')),-420,-215,840,30,24,true,up and WHT or GRY)
   st.netPage=math.max(0,math.min(st.netPage or 0,math.floor(math.max(#games-1,0)/6)))
   local first
   for r=1,6 do
    local g=games[st.netPage*6+r] if not g then break end
    local y=-175+(r-1)*62
    local busy=g.st~='lobby'
    R(o,-420,y,840,56,PNL,0.95)
    T(o,string.upper(tostring(g.name)),-400,y+12,300,32,28,true,busy and GRY or WHT)
    -- [browser] names: a host on an older build sends the map ref and its MP mode setting for a Warzone map too
    local gmap,gmode=tostring(g.map),tostring(g.mode)
    for _,m in ipairs(BRMAPS) do if m.ref==gmap then gmap=m.name end end
    for _,m in ipairs(lanMaps()) do if m.ref==gmap and m.name then gmap=m.name end end
    local brm=false for _,m in ipairs(BRMAPS) do if m.ref==tostring(g.map) or m.name==gmap then brm=true end end
    if brm and not (gmode:upper():find('ROYALE',1,true) or gmode:upper():find('RESURGENCE',1,true)) then gmode='WARZONE' end
    T(o,string.upper(gmode),-95,y+16,240,26,20,true,GRY)
    T(o,(string.upper(gmap):gsub('^MP_',''):gsub('_',' ')),140,y+16,170,26,20,true,GRY)
    local cnt=tonumber(g.max) and (tostring(g.n)..'/'..tostring(g.max)) or (tostring(g.n)..(tonumber(g.n)==1 and ' PLAYER' or ' PLAYERS'))
    T(o,cnt..(busy and '  IN MATCH' or ''),300,y+6,110,24,20,true,busy and GRY or ACC)
    -- [ping] measured before joining (wzmnet.c: addresses swapped over the broker, then echo packets between the carriers)
    local pg=tonumber(g.ping) or -1
    local lock=tonumber(g.pw)==1   -- [private] needs a password; tells nobody its address, so no ping before joining
    T(o,lock and 'PASSWORD' or (pg>=0 and (math.floor(pg)..' MS') or 'PING ...'),300,y+32,110,20,16,true,lock and ACC or (pg<0 and GRY or G.pingColor(pg)))
    local gid,gname=g.id,tostring(g.name)
    H(o,o,'WZMLaG'..r,-420,y,840,56,function()
     if busy then st.status='THAT GAME IS IN A MATCH. WAIT FOR ITS LOBBY.';G.laOpen(menu) return end
     if lock then st.mode='pw';st.pwFor={id=gid,name=gname};st.pw='';st.status=nil;G.navFocus.la=nil;G.laOpen(menu) return end
     G.laNetJoin(gid,gname)
     G.laOpen(menu)
    end)
    first=first or ('WZMLaG'..r)
   end
   local more=#games>6
   if more then
    R(o,-420,200,200,70,PNL,0.95);T(o,'< PREV',-420,215,200,40,30,false,WHT)
    H(o,o,'WZMLaNetPrev',-420,200,200,70,function() st.netPage=math.max(0,(st.netPage or 0)-1);G.laOpen(menu) end)
    R(o,-210,200,200,70,PNL,0.95);T(o,'NEXT >',-210,215,200,40,30,false,WHT)
    H(o,o,'WZMLaNetNext',-210,200,200,70,function() st.netPage=(st.netPage or 0)+1;G.laOpen(menu) end)
   end
   R(o,0,200,200,70,PNL,0.95);T(o,'BACK',0,215,200,40,30,false,WHT)
   H(o,o,'WZMLaNetBack',0,200,200,70,function() st.mode='ask';st.status=nil;G.laOpen(menu) end)
   R(o,210,200,210,70,PNL,0.95);T(o,'INTERNET OFF',210,219,210,34,24,false,GRY)
   H(o,o,'WZMLaNetOff',210,200,210,70,function() G.pending[#G.pending+1]='lan:net_p2p=0';cfg.net_p2p_next=0;st.status='INTERNET PLAY IS OFF FROM THE NEXT START.';G.laOpen(menu) end)
   local f=G.navFocus.la
   if not (f and f:find('^WZMLa[GN]')) or (f:find('^WZMLaG') and not first) then G.navFocus.la=first or 'WZMLaNetBack' end
   if st.net then T(o,tostring(cfg.net_join_msg or ''),-420,170,840,24,20,true,ACC) end
  end
  function G.netTick(name)
   local cfg=type(G.cfg)=='table' and G.cfg or {}
   if tonumber(cfg.net_p2p)~=1 then return end
   local st=G.la
   st.nt=(st.nt or 0)+1
   -- hosting: keep our list entry up to date (mode, map, players, lobby / match); gone when hosting stops
   local hosting=G.lan.hosting and not G.lan.joined
   if hosting and st.nt%10==0 then
    local lab=rawget(_G,'ProjectWZMLocalCustomization') lab=type(lab)=='table' and lab or {}
    local mode,map=tostring(lab.mpMode or 'war'),tostring(lab.selectedMap or 'mp_mgl_slaughterhouse')
    for _,m in ipairs(lanModes()) do if m.ref==lab.mpMode and m.name then mode=m.name end end
    for _,m in ipairs(lanMaps()) do if m.ref==lab.selectedMap and m.name then map=m.name end end
    -- [browser] a Warzone map: its own name and the BR mode (RESURGENCE / BATTLE ROYALE + squad size), not the MP mode
    -- setting (a Rebirth Island lobby was listed as "TEAM DEATHMATCH  MGL ESCAPE4  2/12", player video 2026-12-07);
    -- the player limit "12" is MP only (BR: no limit sent, the list shows the player count)
    local maxp='12'
    if not isMPMap(lab.selectedMap) then
     local ok,mn,md=pcall(G.playSummary) if ok and mn and mn~='' then map=mn mode=md end
     maxp='-'
    end
    local n=1 pcall(function() n=#lobbyMembers() end) if n<1 then n=1 end
    local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end)
    local ad=(mode..'|'..map..'|'..n..'|'..maxp..'|'..(ig and 'match' or 'lobby')..'|'..(G.hostSec() or '')):gsub('[\n\r]','')   -- [section] the side last
    G.pending[#G.pending+1]='lan:net_host='..ad;st.netListed=true
   -- (2026-12-20) every match gives the menus a new Lua state (st.netListed lost): a game whose lobby closed with the match
   -- stayed in everyone's list until the next start. In the main menu, not hosting and no lobby kept: take it off too.
   elseif not hosting and (st.netListed or (name=='MainMenuMobile' and tonumber(cfg.net_hosting)==1 and tonumber(cfg.lobby_hosting)~=1)) then st.netListed=nil;G.pending[#G.pending+1]='lan:net_host=0' end
   -- joining: wait for the path, then the normal JOIN BY IP flow to the host's 10.77 address
   local nj=st.net
   if nj then
    nj.t=nj.t+1
    if cfg.net_join=='connected' and not nj.started then
     nj.started=true
     local vip=tostring(cfg.net_join_vip or '')
     G.pending[#G.pending+1]='lan:online=1';G.pending[#G.pending+1]='lan:ip='..vip;G.pending[#G.pending+1]='lan:poll=1'
     st.joining={t=0,ip=vip,name=nj.name};st.status='CONNECTED. JOINING '..string.upper(nj.name)..'...'
     G.log[#G.log+1]='log:online: internet path to '..nj.name..' open ('..tostring(cfg.net_join_msg)..'), joining '..vip
     if G.laRoot and st.menu then G.laOpen(st.menu) end
    elseif cfg.net_join=='failed' and nj.t>2 then
     st.status=tostring(cfg.net_join_msg or 'COULD NOT CONNECT.');st.net=nil;G.pending[#G.pending+1]='lan:net_cancel'
     G.log[#G.log+1]='log:online: internet join failed: '..st.status
     if tostring(cfg.net_join_why)=='pw' and st.mode=='net' then st.mode='pw';st.pwFor={id=nj.id,name=nj.name};st.pw='';G.navFocus.la=nil end   -- [private] type it again
     if G.laRoot and st.menu then G.laOpen(st.menu) end
    elseif nj.started and not st.joining then st.net=nil;G.pending[#G.pending+1]='lan:net_cancel' end
   end
   -- the open list follows changes (rebuilt only when something shown changed)
   if G.laRoot and st.mode=='net' and st.menu and name=='MainMenuMobile' then
    if st.nt%15==1 then G.pending[#G.pending+1]='lan:net_ping' end   -- [ping] while the list is open: measure the listed games
    local sig=tostring(cfg.net_brokers)..'/'..tostring(cfg.net_join_msg)
    for _,g in ipairs(laNetGames(cfg)) do local pg=tonumber(g.ping) or -1 sig=sig..'|'..tostring(g.id)..tostring(g.n)..tostring(g.st)..tostring(g.pw)..(pg<0 and '-' or tostring(math.floor(pg/10))) end
    if sig~=st.netSig and not G.tdHeld() then st.netSig=sig;G.laOpen(st.menu) end
   end
  end
  -- JOIN BY IP: search again every ~2 s until that host answers (or ~10 s), then join the game it reports
  function G.laTick(name,menu)
   local st=G.la
   pcall(G.netTick,name)
   if G.laRoot and name~='MainMenuMobile' then G.laClose() end
   if G.laRoot and st.mode=='ask' and G.lan.hosting and st.menu then   -- [kick] the lobby panel follows joins / leaves
    local ok,h=pcall(G.lobbyScan) local sig=(ok and G.lobbySig(h) or '')..'/'..G.lobbyMax()
    if sig~=st.lobSig and not G.tdHeld() then local first=st.lobSig==nil st.lobSig=sig if not first then G.laOpen(st.menu) end end
   end
   local j=st.joining if not j then return end
   j.t=j.t+1
   if j.joined then
    if j.t-j.joined>=10 then st.joining=nil;G.pending[#G.pending+1]='lan:poll=0';G.laClose() end
    return
   end
   -- each search empties the game's found-games list at once, but G.lan.list (from the cfg) still holds the last one
   -- for a tick or two: joining from it took an empty entry (no host address -> join error 41, "unable to connect",
   -- always after the host had restarted its lobby). So only a list that arrived after our own search counts.
   if j.t%10==1 then G.pending[#G.pending+1]='lan:search';j.gen=G.lan.gen end
   if j.gen==nil or G.lan.gen==j.gen then
    if j.t>=50 then
     st.joining=nil;G.pending[#G.pending+1]='lan:poll=0'
     st.status='NO GAME FOUND AT '..j.ip..'. IS IT HOSTING, AND ARE ITS PORTS OPEN?'
     if G.laRoot and st.menu then G.laOpen(st.menu) end
    end
    return
   end
   -- the found games (no addresses in them): our own lobby answers the search too, so games under our own name are skipped
   local list=G.lan.list or {}
   local me=string.lower(tostring(G.pname or (type(G.cfg)=='table' and G.cfg.player_name) or ''))
   local pick
   -- [channel] a game of our version first (on the same network others may answer too, or before the typed address)
   local fit for i,info in ipairs(list) do local hn=string.lower(tostring(info):match('|hostname|([^|]*)') or '') if hn~=me or me=='' then pick=pick or i if not fit and G.wzvFits(info) then fit=i end end end
   pick=fit or pick
   if j.name then local nf,nany for i,info in ipairs(list) do if string.lower(tostring(info):match('|hostname|([^|]*)') or '')==string.lower(j.name) then nany=nany or i if not nf and G.wzvFits(info) then nf=i end end end   -- [browser] the host picked in the list
    pick=nf or nany or pick end
   if pick and not G.wzvFits(list[pick]) and j.t<30 then return end   -- [channel] only another version so far: search on (~6 s) before refusing
   if pick then
    local name=tostring(list[pick]):match('|hostname|([^|]*)') or j.ip
    if G.lanJoin(pick,name)==false then   -- [channel] another version: refused (the dialog says why)
     st.joining=nil;G.pending[#G.pending+1]='lan:poll=0';st.status=G.lan.status
     if G.laRoot and st.menu then G.laOpen(st.menu) end
     return
    end
    j.joined=j.t;st.status='JOINING '..string.upper(name)..'...'
    G.log[#G.log+1]='log:online: joining entry '..pick..' ('..tostring(list[pick])..')'
    if G.laRoot and st.menu then G.laOpen(st.menu) end
   elseif j.t>=50 then
    st.joining=nil;G.pending[#G.pending+1]='lan:poll=0'
    st.status='NO GAME FOUND AT '..j.ip..'. IS IT HOSTING, AND ARE ITS PORTS OPEN?'
    if G.laRoot and st.menu then G.laOpen(st.menu) end
   end
  end

  ------------------------------------------------------------------------------------------------ controller
  local prevRoot=G.opNavRootPrev or G.navRoot;G.opNavRootPrev=prevRoot
  function G.navRoot()
   if not (G.overlay or G.lanOverlay or G.playOverlay) then
    if G.loRoot and G.loFor then
     local ok,t=pcall(function() return LUI.FlowManager.GetStackTop(LUI.FlowManager.GetFlowManager(LUI.primaryRoot)).menu end)
     if ok and t==G.loFor and G.pkRoot and G.pkFor==t then return G.pkRoot,'pk' end
     if ok and t==G.loFor then return G.loRoot,'lo' end
    end
    if G.laRoot and G.topName=='MainMenuMobile' then return G.laRoot,'la' end
    if G.opRoot and G.topName=='MainMenuMobile' then return G.opRoot,'op' end
    if G.ilRoot and G.topName=='MobileIngameLoadoutSelection' then return G.ilRoot,'il' end
    if G.bkRoot and G.topName=='MainMenuMobile' then return G.bkRoot,'bk' end
   end
   return prevRoot()
  end
  local prevEvent=G.opNavEventPrev or G.navEvent;G.opNavEventPrev=prevEvent
  function G.navEvent(k)
   local root,kind=G.navRoot()
   if (k=='L' or k=='R') and (kind=='hub' or kind=='lo' or kind=='op' or kind=='bk') then G.navShown=true;G.pcSwitch(k) return end
   if kind=='op' then return opEvent(k) end
   if kind=='pk' then return G.pkEvent(k) end
   if kind=='la' then
    G.navShown=true
    if k=='B' then if G.la.mode=='ip' or G.la.mode=='net' then G.la.mode='ask';G.la.status=nil;G.la.joining=nil;G.laOpen(G.la.menu) else G.laClose() end return end
    return G.gnOursEvent(k)
   end
   if kind=='bk' then G.navShown=true if k=='B' then G.bkClose() return end return G.gnOursEvent(k) end
   if kind=='il' then
    G.navShown=true
    if k=='B' then pcall(LUI.FlowManager.RequestLeaveMenu,G.ilFor) return end
    if k=='L' or k=='R' then G.il={idx=1,left=0};ilTab(G.ilFor,k=='L' and 1 or 2) return end
    if k=='A' or k=='<' or k=='>' then return ilEvent(k) end
    return G.gnOursEvent(k)
   end
   if kind~='lo' then return prevEvent(k) end
   G.navShown=true
   if G.loAct then return end
   if k=='B' then local m=G.loFor local b=m and find(m,'MobileBackButton',0) if b then press(b) else pcall(LUI.FlowManager.RequestLeaveMenu,m) end return end
   if (k=='l' or k=='r') and secBR()~=nil then return end   -- [section] the side fixes the mode
   if k=='l' or k=='r' then local br=(k=='r') if isBR()~=br then G.loKeepBR=br;G.loKeep=1;G.navFocus.lo='WZMLoRow1';G.loAct={kind='mode',br=br,step=0} end return end
   return G.gnOursEvent(k)
  end
 end
 -- ===== Android launcher (wzm_android.js, setting android_launcher=1) =====================================================
 -- Shown from the first menu of the boot (the game's content install screen) until PLAY, over every menu and Lua state of
 -- the boot (the screen is built again in each new state; wzm_android.js keeps "PLAY pressed" and "game ready").
 -- Left: patch notes (WZMAndroidNotes, built into the bundle by tools/android/make_android.py, plus the server's notes
 -- of an update). Right: the mod update (wzm_android.js updater), the game content (CDNI content packs: download /
 -- pause), map detail (the stream prefetch, Prefetch.Resume / Pause 'mainHub', setting map_detail_dl) and PLAY. The game
 -- keeps loading behind it; PLAY waits for the main menu to be ready (cfg.boot_ready) and then lets the player in.
 G.LN_LINES=21
 local LN_YEL,LN_YEL2,LN_INK,LN_STRIP,LN_STRIPT=15527024,13487690,1710618,6052922,15856964
 local function lnNat(t,hex) if type(t)~='table' then return nil end for k,v in pairs(t) do if tostring(k):find(hex,1,true) then return v end end end
 local function lnGB(n) n=tonumber(n) or 0 if n>=1073741824 then return string.format('%.1f GB',n/1073741824) end return string.format('%d MB',math.floor(n/1048576+0.5)) end
 local function lnKB(n) n=tonumber(n) or 0 if n>=1048576 then return string.format('%.1f MB',n/1048576) end return string.format('%d KB',math.floor(n/1024)) end
 local function lnWrap(s,n)
  local out={}
  for para in (tostring(s or '')..'\n'):gmatch('(.-)\r?\n') do
   local ind=para:match('^%s*%- ') and '   ' or ''
   local line=''
   for w in para:gmatch('%S+') do
    if line~='' and #line+1+#w>n then out[#out+1]=line;line=ind..w else line=(line=='') and w or (line..' '..w) end
   end
   out[#out+1]=line
  end
  return out
 end
 -- the content packs that make up the game (mandatory, deferred mandatory, maps; not the language packs)
 function G.lnContent(force)
  -- only on the main menu: during splash_screens (state change) the CDNI natives read a null pointer; pcall can't
  -- catch that, the native fault leaves the Lua state broken and the game crashed in LuaJIT a little later (S25 /
  -- Z Flip 7, 2026-12-02, "access violation accessing 0x0" at step ln every 2 s). Elsewhere: the last values.
  -- Galaxy A55 (2026-12-02): they also fault on MainMenuMobile in the first seconds of a Lua state (the game switches
  -- states right after the menu shows) and now and then later. So only after the menu has been up for 6 s in this
  -- state (G.lnStable, counted in G.lnTick), and G.lnTick stops asking once the launcher page is closed.
  if G.topName~='MainMenuMobile' or not G.lnStable then return G.lnContentLast end
  -- HONOR CRT-NX3 (2026-12-03, build 2040): they also faulted on a main menu that had been up for minutes, with the
  -- pack summary asking every 2 s (and, with LAUNCHER AT START off, asking forever). So ask as rarely as possible:
  -- at most every 10 s (50 ticks), and not again in this Lua state once all content is installed, unless a
  -- download / pause button was used (force).
  local now=G.lnClock or 0
  if not force and (G.lnContentDone or (G.lnContentAt and now-G.lnContentAt<50)) then return G.lnContentLast end
  G.lnContentAt=now
  local C=rawget(_G,'CDNI'); local f=lnNat(C,'54a1c71f3a918166')
  if not f then return nil end
  local ok,p=pcall(f); if not ok or type(p)~='table' then return nil end
  local s={tot=0,got=0,missing=0,busy=0,paused=0,n=0,packs={}}
  for _,k in ipairs(p) do if k.type==1 or k.type==2 or k.type==4 then
   s.n=s.n+1;s.packs[#s.packs+1]=k
   s.tot=s.tot+(tonumber(k.totalSize) or 0);s.got=s.got+(tonumber(k.downloadedSize) or 0)
   if k.status==0 then s.missing=s.missing+1 elseif k.status==3 then s.paused=s.paused+1 elseif k.status~=5 then s.busy=s.busy+1 end
  end end
  local fr=lnNat(C,'23fc63ed12ab701d'); if fr then local ok2,v=pcall(fr) if ok2 then s.free=tonumber(v) end end
  G.lnContentLast=s
  G.lnContentDone=(s.missing+s.paused+s.busy==0)
  return s
 end
 function G.lnDownload(start)
  local s=G.lnContent(true); local C=rawget(_G,'CDNI'); if not s then return end
  local dl,pause=lnNat(C,'d405c27a630cef14'),lnNat(C,'eaa122ad0637573f')
  local n=0
  for _,k in ipairs(s.packs) do
   if start and (k.status==0 or k.status==3) and dl then if pcall(dl,k.index,0) then n=n+1 end
   elseif not start and k.status~=0 and k.status~=3 and k.status~=5 and pause then if pcall(pause,k.index) then n=n+1 end end
  end
  G.log[#G.log+1]='log:launcher: content '..(start and 'download started' or 'download paused')..' ('..n..' pack(s))'
  G.lnContentDone=nil;G.lnContentAt=nil   -- the pack states change now: the next summary asks again
 end
 -- the map detail stream (the phone's "download map detail"): on / off, applied once per Lua state after the Lab has
 -- started it (lab.streamingInitialized in defaultLua.lua)
 function G.lnMapDetail(cfg)
  local want=tonumber(cfg.map_detail_dl)~=0
  local lab=rawget(_G,'ProjectWZMLocalCustomization')
  if not (type(lab)=='table' and lab.streamingInitialized) or G.lnPf==want then return end
  local f=lnNat(rawget(_G,'Prefetch'),want and '9b55c27cd76b4eea' or '49c3daa7c502684d')
  if f and pcall(f,'mainHub') then G.lnPf=want;G.log[#G.log+1]='log:launcher: map detail download '..(want and 'on' or 'off') end
 end
 function G.lnClose() local o=G.lnRoot;G.lnRoot=nil;G.lnFor=nil;G.lnSig=nil;if o then pcall(function() o:RemoveFromParent() end) end end
 function G.lnPlay() if not G.lnWant then G.lnWant=true;G.cmd('launcher','play');G.log[#G.log+1]='log:launcher: play' end end
 function G.lnScroll(d) G.lnTop=math.max(1,(G.lnTop or 1)+d*(G.LN_LINES-3));G.lnNotesShown=nil end
 local function lnModState(c)
  local st=tostring(c.upd_state or '')
  if st=='checking' then return 'CHECKING FOR UPDATES...','',nil end
  if st=='current' then return 'UP TO DATE','THE NEWEST BUILD IS INSTALLED.','check' end
  if st=='available' then return 'UPDATE: BUILD '..tostring(c.upd_remote),(tonumber(c.upd_size) or 0)>0 and ('DOWNLOAD SIZE '..lnKB(c.upd_size)) or '','download' end
  if st=='downloading' then return 'DOWNLOADING BUILD '..tostring(c.upd_remote),lnKB(c.upd_got)..((tonumber(c.upd_size) or 0)>0 and (' / '..lnKB(c.upd_size)) or ''),nil end
  if st=='ready' then local r=tonumber(c.upd_restart) or 0 return 'BUILD '..tostring(c.upd_have)..' DOWNLOADED',r>0 and ('THE GAME RESTARTS ITSELF IN '..r..' S.') or 'CLOSE AND REOPEN THE GAME TO USE IT.',nil end
  if st=='error' then return 'UPDATE CHECK FAILED',string.upper(tostring(c.upd_err or ''):sub(1,70)),'check' end
  return 'NOT CHECKED YET','','check'
 end
 local function lnContentState(s)
  if not s then return 'CHECKING THE GAME CONTENT...','',nil end
  local free=s.free and ('  |  '..lnGB(s.free)..' FREE') or ''
  if s.busy>0 then return 'DOWNLOADING '..lnGB(s.got)..' / '..lnGB(s.tot),s.busy..' PACK(S) IN PROGRESS'..free,'pause' end
  if s.missing+s.paused>0 then return lnGB(s.got)..' / '..lnGB(s.tot)..' INSTALLED',(s.missing+s.paused)..' PACK(S) NOT DOWNLOADED'..free,'download' end
  return 'ALL CONTENT INSTALLED',lnGB(s.tot)..' IN '..s.n..' PACK(S)'..free,nil
 end
 function G.lnBuild(parent,cfg,sig)
  G.lnClose()
  local o=LUI.UIButton.new();o.id='WZMLauncher';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
  G.rootTap(o)   -- takes the touches the game's menu would get
  local bg=LUI.UIImage.new();bg:SetAnchorsAndPosition(0,0,0,0,0,0,0,0);bg:SetRGBFromInt(526344);o:addElement(bg)
  pcall(function() local pic=LUI.UIImage.new();pic:SetAnchorsAndPosition(0,0,0,0,0,0,0,0);pic:setImage(RegisterMaterial('loading_mp_generic_bg'));pic:SetAlpha(0.25);o:addElement(pic) end)
  rect(o,-960,-540,1920,90,0,0.8)
  colored(text(o,'WARZONE MOBILE',-920,-516,700,46,40,true),LN_YEL)
  colored(text(o,'RECOMP MOD  |  BUILD '..tostring(cfg.build or '?'),280,-508,640,30,24,false),GREY)
  local T={};G.lnT=T
  -- patch notes
  rect(o,-920,-420,880,860,PANEL,0.92);rect(o,-920,-420,880,5,LN_YEL,1)
  colored(text(o,'PATCH NOTES',-890,-400,820,40,34,true),LN_YEL)
  T.notes={} for i=1,G.LN_LINES do T.notes[i]=text(o,'',-890,-342+(i-1)*33,820,30,22,true) end
  button(o,'WZMLnUp','PAGE UP',-890,378,200,46,false,function() G.lnScroll(-1) end,22)
  button(o,'WZMLnDown','PAGE DOWN',-670,378,200,46,false,function() G.lnScroll(1) end,22)
  G.tsAdd(o,-920,-350,880,G.LN_LINES*33,33,false,function(d) G.lnTop=math.max(1,(G.lnTop or 1)+d);G.lnNotesShown=nil end)
  T.page=colored(text(o,'',-440,388,380,30,20,false),GREY)
  -- cards
  local function card(y,h,title) rect(o,40,y,880,h,PANEL,0.92);rect(o,40,y,6,h,LN_YEL,1);colored(text(o,title,70,y+16,500,34,28,true),LN_YEL) end
  local m1,m2,mAct=lnModState(cfg)
  card(-420,170,'RECOMP MOD')
  T.m1=text(o,m1,70,-354,560,34,26,true);T.m2=colored(text(o,m2,70,-312,560,30,21,true),GREY)
  if mAct=='download' then button(o,'WZMLnModDl','DOWNLOAD',660,-350,230,70,true,function() G.cmd('upd','download') end,26)
  elseif mAct=='check' then button(o,'WZMLnModCheck','CHECK',660,-350,230,70,false,function() G.cmd('upd','check') end,26) end
  local c1,c2,cAct=lnContentState(G.lnContent())
  card(-230,170,'GAME CONTENT')
  T.c1=text(o,c1,70,-164,560,34,26,true);T.c2=colored(text(o,c2,70,-122,560,30,21,true),GREY)
  if cAct=='download' then button(o,'WZMLnContentDl','DOWNLOAD',660,-160,230,70,true,function() G.lnDownload(true) end,26)
  elseif cAct=='pause' then button(o,'WZMLnContentPause','PAUSE',660,-160,230,70,false,function() G.lnDownload(false) end,26) end
  card(-40,170,'MAP DETAIL')
  text(o,'HIGH-DETAIL MAP DATA, DOWNLOADED IN THE',70,26,560,30,21,true)
  text(o,'BACKGROUND WHILE YOU PLAY.',70,58,560,30,21,true)
  local md=tonumber(cfg.map_detail_dl)~=0
  button(o,'WZMLnMdOn','ON',660,-26,110,60,md,function() G.cmd('map_detail_dl',1) end,24)
  button(o,'WZMLnMdOff','OFF',780,-26,110,60,not md,function() G.cmd('map_detail_dl',0) end,24)
  -- PLAY (the lobby's button: yellow, olive strip below)
  rect(o,40,170,880,190,LN_YEL,1)
  T.play=colored(text(o,'',40,215,880,90,80,false),LN_INK)
  rect(o,40,360,880,64,LN_STRIP,1)
  T.strip=colored(text(o,'',40,377,880,32,26,false),LN_STRIPT)
  hit(o,'WZMLnPlay',40,170,880,254,function() G.lnPlay() end)
  G.navFocus.ln=G.navFocus.ln or 'WZMLnPlay'
  G.lnNotesShown=nil;G.lnSig=sig
  parent:addElement(o);G.lnRoot=o;G.lnFor=parent
 end
 function G.lnUpdate(cfg)
  local T=G.lnT; if not T then return end
  -- notes (rebuilt when the page or the text changes)
  local srv=(cfg.upd_state=='available' or cfg.upd_state=='downloading' or cfg.upd_state=='ready') and tostring(cfg.upd_notes or '') or ''
  local key=tostring(G.lnTop or 1)..'|'..srv
  if G.lnNotesShown~=key then
   G.lnNotesShown=key
   local all={}
   if srv~='' then all[#all+1]='# NEW IN BUILD '..tostring(cfg.upd_remote) for _,l in ipairs(lnWrap(string.upper(srv),66)) do all[#all+1]=l end all[#all+1]='' end
   for _,l in ipairs(lnWrap(rawget(_G,'WZMAndroidNotes') or 'NO NOTES IN THIS BUILD.',66)) do all[#all+1]=l end
   local top=math.min(G.lnTop or 1,math.max(1,#all-G.LN_LINES+1));G.lnTop=top
   for i=1,G.LN_LINES do
    local l=all[top+i-1] or ''
    local head=l:sub(1,2)=='# '
    pcall(function() T.notes[i]:setText(head and l:sub(3) or l);T.notes[i]:SetRGBFromInt(head and LN_YEL or 16777215) end)
   end
   pcall(function() T.page:setText(#all>G.LN_LINES and ('LINES '..top..'-'..math.min(#all,top+G.LN_LINES-1)..' OF '..#all) or '') end)
  end
  local m1,m2=lnModState(cfg);pcall(function() T.m1:setText(m1);T.m2:setText(m2) end)
  local c1,c2=lnContentState(G.lnContent());pcall(function() T.c1:setText(c1);T.c2:setText(c2) end)
  local ready=tonumber(cfg.boot_ready)==1
  local want=G.lnWant or tonumber(cfg.launcher_want)==1
  pcall(function()
   T.play:setText(ready and 'PLAY' or (want and 'STARTING' or 'PLAY'))
   T.strip:setText(ready and 'OFFLINE  |  RECOMP MOD' or (want and 'THE GAME IS STILL LOADING, IT STARTS BY ITSELF' or 'THE GAME IS LOADING IN THE BACKGROUND...'))
  end)
 end
 function G.lnTick(top,name,cfg)
  if type(cfg)~='table' or not G.android then return end
  -- the game's content natives (CDNI pack list / downloads, Prefetch) fault natively at times (null pointer; pcall can't
  -- catch it, the game dies a few seconds later): only call them once the main menu has been up for 6 s (30 ticks) in
  -- this Lua state, and the pack summary / content buttons only while the launcher page is open
  G.lnClock=(G.lnClock or 0)+1
  if name=='MainMenuMobile' then G.lnMenuT=(G.lnMenuT or 0)+1 else G.lnMenuT=0 end
  G.lnStable=G.lnMenuT>=30
  if G.lnStable then pcall(G.lnMapDetail,cfg) end
  -- launcher_page (wzm_android.js): LAUNCHER AT START is on and the page has not been closed yet. With the launcher
  -- off launcher_done never turns 1, so this used to poll the content natives every 2 s for the whole session (HONOR).
  local pageOpen=tonumber(cfg.launcher_page)==1 and tonumber(cfg.launcher_done)~=1
  -- the launcher page's content buttons (wzm_android.js content_req) and the pack summary it shows (lnp: lines)
  local rid=tonumber(cfg.content_req_id) or 0
  if pageOpen and G.lnStable and rid>0 and rid~=G.lnReqDone and (cfg.content_req=='download' or cfg.content_req=='pause') and G.lnContent() then
   G.lnReqDone=rid;G.lnDownload(cfg.content_req=='download');G.cmd('content_req_done',rid)
  end
  G.lnPackT=(G.lnPackT or 0)+1
  if pageOpen and G.lnStable and G.lnPackT%10==1 then local s=G.lnContent()
   if s then local j=string.format('{"tot":%.0f,"got":%.0f,"missing":%d,"busy":%d,"paused":%d,"n":%d,"free":%.0f}',s.tot,s.got,s.missing,s.busy,s.paused,s.n,s.free or 0)
    if j~=G.lnPackJ then G.lnPackJ=j;G.pending[#G.pending+1]='lnp:'..j end end end
  if tonumber(cfg.launcher_on)~=1 then if G.lnRoot then G.lnClose() end return end
  local menu=top and top.menu; if not menu then return end
  if not G.lnAsked then G.lnAsked=true
   if tonumber(cfg.auto_update)~=0 and tostring(cfg.upd_state or '')=='' then G.cmd('upd','check') end end
  local _,_,mAct=lnModState(cfg); local _,_,cAct=lnContentState(G.lnContent())
  local sig=tostring(mAct)..'|'..tostring(cAct)..'|'..tostring(cfg.map_detail_dl)
  if G.lnFor~=menu or G.lnSig~=sig or not G.lnRoot then G.lnBuild(menu,cfg,sig) end
  -- stay the last (topmost) child of the menu: the PC main menu and other overlays are added later
  local last,c=nil,menu:getFirstChild() while c do last=c;c=c:getNextSibling() end
  if last~=G.lnRoot then pcall(function() G.lnRoot:RemoveFromParent();menu:addElement(G.lnRoot) end) end
  G.lnUpdate(cfg)
 end
 do local prevRoot,prevEvent=G.navRoot,G.navEvent
  function G.navRoot() if G.lnRoot then return G.lnRoot,'ln' end return prevRoot() end
  function G.navEvent(k)
   if G.lnRoot then
    if k=='S' then G.lnPlay() return end
    if k=='L' or k=='R' then G.lnScroll(k=='L' and -1 or 1) return end
    if k=='B' then return end
   end
   return prevEvent(k)
  end
 end
 -- [moremodes] the DMZ backpack page has the controller while it is open
 do local prevRoot,prevEvent=G.navRoot,G.navEvent
  function G.navRoot() if G.raidO then return G.raidO,'aar' end if G.bagO then return G.bagO,'bag' end return prevRoot() end   -- [raidend]
  function G.navEvent(k)
   if G.bagO then if not G.bagNav(k) then return end
    prevEvent(k) local i=tonumber((tostring(G.navFocus.bag):gsub('WZMBag',''))) if i and i~=G.bagSel then G.bagSel=i G.bagSig=nil end return end
   return prevEvent(k)
  end
 end
 -- PC mouse wheel on our pages (w = up, W = down, from runtime/shims_window.c while set:wheel_nav=1): one notch = one step
 -- of the page's list, like up / down (the list scrolls with it); OPERATORS: the operator row left / right; the in-match
 -- loadouts: left / right; the main menu hub has no list: nothing (the old swipe could hit START MATCH there)
 do local prevEvent=G.navEvent
  function G.navEvent(k)
   if k=='w' or k=='W' then
    local _,kind=G.navRoot()
    if not kind or kind=='hub' or kind=='aar' or kind=='game' then return end
    if kind=='op' then return prevEvent(k) end
    if kind=='il' then return prevEvent(k=='w' and '<' or '>') end
    if kind=='ln' then if G.lnScroll then G.lnScroll(k=='w' and -1 or 1) end return end
    k=(k=='w') and 'U' or 'D'
   end
   return prevEvent(k)
  end
 end
 -- [gfxui] the settings page's own up / down / left / right / wheel (outermost, after the wheel mapping above)
 -- controller / wheel on this page: up / down row by row (key rows: SET / ADD / RESET columns), tabs above, DONE below
 do local prev=G.gfxNavPrev or G.navEvent;G.gfxNavPrev=prev
  function G.navEvent(k)
   local root,kind=G.navRoot()
   if kind~='gfx' or not G.gfxLines then return prev(k) end
   if k=='w' or k=='W' then G.gfxScroll(k=='w' and -2 or 2) return end
   if k=='L' or k=='R' then G.gfxTop=1 return prev(k) end
   if k~='U' and k~='D' and k~='<' and k~='>' then return prev(k) end
   G.navShown=true
   local f=tostring(G.navFocus.gfx or '')
   local L=G.gfxLines
   local at,col
   if f:find('^WZMGfxTab') then at='tab' elseif f=='WZMGfxDone' then at='done' else
    for i,l in ipairs(L) do if not l.head then
     if f=='WZMGfxRow_'..tostring(l.key or l.kb) then at=i;col=1 end
     if l.kb then for c,s in ipairs({'Set','Add','Reset'}) do if f=='WZMKb'..s..'_'..l.kb then at=i;col=c end end end
    end end
   end
   local function rowId(i,c) local l=L[i] if l.kb then return 'WZMKb'..({'Set','Add','Reset'})[math.max(1,math.min(3,c or 1))]..'_'..l.kb end return 'WZMGfxRow_'..tostring(l.key) end
   local function go(i,c) G.navFocus.gfx=rowId(i,c);G.gfxWant=i;G.gfxWantEnd=i;G.close();G.open(G.parent) end
   local function step(i,d) local j=i+d while L[j] and L[j].head do j=j+d end return L[j] and j or nil end
   if k=='U' or k=='D' then
    local dn=k=='D'
    if at=='tab' then if dn then local i=step(G.gfxTop-1,1) if i then go(i,1) end end return end
    if at=='done' then if not dn then local i=step(#L+1,-1) if i then go(i,col) end end return end
    if not at then local i=step(G.gfxTop-1,1) if i then go(i,1) end return end
    local j=step(at,dn and 1 or -1)
    if j then go(j,col)
    elseif dn then G.navFocus.gfx='WZMGfxDone';G.close();G.open(G.parent)
    else G.navFocus.gfx='WZMGfxTab'..G.tab;G.gfxTop=1;G.close();G.open(G.parent) end
    return
   end
   local d=(k=='>') and 1 or -1
   if at=='tab' then local n=#G.tabs G.tab=((G.tab-1+d)%n)+1;G.gfxTop=1;G.navFocus.gfx='WZMGfxTab'..G.tab;G.close();G.open(G.parent) return end
   if type(at)=='number' then local l=L[at]
    if l.kb then go(at,math.max(1,math.min(3,(col or 1)+d))) return end
    if l.opts or l.num then G.gfxWant=at;G.gfxWantEnd=at;G.gfxStep(l,d) end
   end
  end
 end
 -- [gfxui] pages drawn by G.listPage (MATCH RULES, BOT SETTINGS): up / down row by row (the list scrolls), left / right
 -- change the value, the buttons at the bottom below the last row
 do local prev=G.listNavPrev or G.navEvent;G.listNavPrev=prev
  function G.navEvent(k)
   local root,kind=G.navRoot()
   local c=G.listCtx
   if kind~='play' or (G.playKind~='rules' and G.playKind~='bots') or not c or G.listFor~=root then return prev(k) end
   if k=='w' or k=='W' then G.listScroll(k=='w' and -2 or 2) return end
   if k~='U' and k~='D' and k~='<' and k~='>' then return prev(k) end
   G.navShown=true
   local L=c.L local F=G.listFoot or {} local f=tostring(G.navFocus.play or '')
   local at,fi
   for i,b in ipairs(F) do if f==b[1] then at='foot';fi=i end end
   if not at then for i,l in ipairs(L) do if not l.head and f=='WZMList_'..l.id then at=i end end end
   local function step(i,d) local j=i+d while L[j] and L[j].head do j=j+d end return L[j] and j or nil end
   local function go(i) G.navFocus.play='WZMList_'..L[i].id;G.listFocus=G.navFocus.play;G.listWant=i;c.a.reopen() end
   if k=='U' or k=='D' then
    local dn=k=='D'
    if at=='foot' then if not dn then local i=step(#L+1,-1) if i then go(i) end end return end
    if not at then local i=step((G.listTop or 1)-1,1) if i then go(i) end return end
    local j=step(at,dn and 1 or -1)
    if j then go(j) elseif dn and F[1] then G.navFocus.play=F[1][1];G.listFocus=F[1][1];c.a.reopen() end
    return
   end
   local d=(k=='>') and 1 or -1
   if at=='foot' then local j=math.max(1,math.min(#F,fi+d)) G.navFocus.play=F[j][1];G.listFocus=F[j][1];c.a.reopen() return end
   if type(at)=='number' and L[at]._step then L[at]._step(d) end
  end
 end
 -- [ui2] the new pages: LB / RB change the tab, the wheel scrolls, and the list follows the controller
 do local prev=G.uNavPrev or G.navEvent;G.uNavPrev=prev
  function G.navEvent(k)
   local root,kind=G.navRoot() if kind~='play' or (G.playKind~='stash' and G.playKind~='map' and G.playKind~='mode') then return prev(k) end
   if (k=='L' or k=='R') and G.playKind=='stash' then G.navShown=true G.dbStep(k=='R' and 1 or -1) return end
   if G.playKind=='stash' and (k=='A' or k=='U' or k=='D' or k=='<' or k=='>') then G.dbNav(k) return end   -- [dbnav]
   local s=G.uScr if k=='w' or k=='W' then if s then s.go(k=='w' and -1 or 1) end return end
   prev(k)
   if s and s==G.uScr and (k=='U' or k=='D') then local it=G.navCurrent(G.navRoot())   -- at the edge of the list: one row further
    if it and it.x>=s.x and it.x<s.x+s.w and (k=='D' and it.y+it.h*2>s.y1 or k=='U' and it.y-it.h<s.y0) then s.go(k=='D' and 1 or -1) end end
  end
 end
 -- Android: the menu tick only runs at 5 Hz (wzm_android.js calls it from its lua_pcall hook every 200 ms), so a game
 -- menu we replace (main menu hub, Gear Up -> LOADOUTS, Gunsmith, in-match loadouts) was drawn by the game for up to
 -- 0.2 s (plus its fade-in) every time it opened or came back, before our page and the hiding came. LUI.FlowManager.Frame
 -- runs once per frame (checked on the RP4 Pro: 60 calls a second): wrapped once per Lua state, it runs the page /
 -- hide steps in the first 3 frames after the top menu changes, before that frame is drawn. Only those steps (no nav,
 -- no launcher, no settings): their log lines and commands wait in G.log / G.pending for the next 5 Hz tick.
 -- PC too (2026-12-02): runtime/lab_offline.c also ticks at 5 Hz (lua_pcall hook on the engine thread, same as the
 -- frame), and the same open / return flash was measured there (fresh game widgets visible until the next tick).
 do
  local FSTEP={MainMenuMobile=true,MobileCustomizationHub=true,MobileGunsmithTabsMenu=true,MobileAttachmentSelect=true,MobileIngameLoadoutSelection=true}
  function G.frameStep()
   if G.fsOff then return end
   local top=topMenu()
   local m=top and top.menu
   if m~=G.fsMenu then G.fsMenu=m;G.fsLeft=3 end
   if (G.fsLeft or 0)<=0 then pcall(G.fsKeepHidden,top,m) return end
   G.fsLeft=G.fsLeft-1
   local name=top and top.name
   if not m or not FSTEP[name] or G.lnRoot or not G.unlocked or type(G.cfg)~='table' or G.cfg.menu_style=='mobile' then return end
   local saved=G.step;G.step='frame'
   G.topName=name
   if name=='MainMenuMobile' then
    if tonumber(G.cfg.hub_full)~=1 then pcall(G.hideHub,top) end
    pcall(G.pcHub,top)
    -- the game's LOADING / STREAMING spinners of the operator model (MobileModelLoadingWidget, twice, and the hub's
    -- HighMipsLoading) came and went in the middle of the PC main menu while models streamed: pinned hidden too
    if G.pcRoot and G.nfHide then
     local c=m:getFirstChild() while c do if c.id=='MobileModelLoadingWidget' then G.nfHide(c,'pcload') end c=c:getNextSibling() end
     local L=m.MobileMainHubLayout if L and L.HighMipsLoading then G.nfHide(L.HighMipsLoading,'pcload') end
    end
   end
   pcall(G.loTick,top,name)
   pcall(G.gsTick,top,name)
   G.fsRuns=(G.fsRuns or 0)+1
   G.step=saved
  end
  -- MAIN MENU STYLE -> MOBILE while the PC hub is up: a hub widget hidden in the first frame of its menu (frame hook)
  -- never ran the game's fade-in, so the alpha G.pcUnhub gives back is 0 (seen on the RP4: play panel, tabs, header
  -- left, season header stayed invisible). Such widgets get their usual alpha (as on a fresh mobile hub) instead.
  function G.pcUnhubFix(menu)
   local L=menu and menu.MobileMainHubLayout
   if not L then return end
   local def={{L.MobilePlayPanel,1},{L.MobileMainHubBottomLeftMenuStack,1},{L.HeaderRight,1},{L.HeaderLeft,1},{L.TopoSeasonHeader,1},
    {L.MatchSummaryBtn,1},{L.SeasonGlow,0.4},{L.Glow,0.6},{L.MatchmakingBanner,1},{menu.MobileEventCountdownPanel,1}}
   for i=1,#def do local w,a=def[i][1],def[i][2]
    if w and not w._wzmPin and w.GetAlpha then local ok,v=pcall(w.GetAlpha,w) if ok and v==0 then pcall(w.SetAlpha,w,a) end end
   end
  end
  -- after those 3 frames, every frame: only the cheap hide of what is under our main menu hub / LOADOUTS page. The game
  -- builds parts of its hub and Gear Up later than that (on PC up to the next 5 Hz tick: HeaderRight, MatchSummaryBtn,
  -- MatchmakingBanner, MobileEventCountdownPanel, PleaseWait, Glow came back new and visible after every return to
  -- the main menu, measured 2026-12-02), and they are hidden in the frame they appear in
  function G.fsKeepHidden(top,m)
   if not m or not top or G.fsOff or G.lnRoot or type(G.cfg)~='table' or G.cfg.menu_style=='mobile' then return end
   local name=top.name
   if name=='MainMenuMobile' then
    if G.pcFor==m and G.pcRoot then
     G.pcHubHide(m)
     local c=m:getFirstChild() while c do if c.id=='MobileModelLoadingWidget' then G.nfHide(c,'pcload') end c=c:getNextSibling() end
     local L=m.MobileMainHubLayout if L and L.HighMipsLoading then G.nfHide(L.HighMipsLoading,'pcload') end
    end
   elseif name=='MobileCustomizationHub' then
    if G.loFor==m and G.loRoot and not G.loAct and G.loHideRest then G.loHideRest(m) end
   end
  end
  function G.frameInstall()
   local FM=LUI and LUI.FlowManager
   if type(FM)~='table' or rawget(FM,'_wzmFrameReal') or type(FM.Frame)~='function' then return end
   local real=FM.Frame
   local function after(...) local g=rawget(_G,'ProjectWZMGfx') if g and g.frameStep then pcall(g.frameStep) end return ... end
   rawset(FM,'_wzmFrameReal',real)
   FM.Frame=function(...) return after(real(...)) end
   G.log[#G.log+1]='log:noflash: menu frame hook on'
  end
 end
 -- model-subscription guard: an error in a subscription callback is fatal in matches (the engine resets the whole LUI,
 -- every global is lost; a joined LAN match on Android hit this ~2x/s in MobileIngameLoadoutSelection.lua:80 ->
 -- 5 fps, player stuck spectating, 2026-12-02). Run the callbacks under xpcall: log the error once with the failing
 -- function's locals / upvalues and skip it, as the game itself does in the front end.
 function G.subGuard()
  local E=rawget(_G,'LUI') and LUI.UIElement
  if type(E)~='table' or rawget(E,'_wzmSubGuard') then return end
  local dbg=rawget(_G,'debug')
  G.subErrN=G.subErrN or 0
  local function describe(v) local t=type(v) if t=='string' then return string.format('%q',v:sub(1,40)) elseif t=='number' or t=='boolean' or t=='nil' then return tostring(v) end return t end
  local function handler(m)
   G.subErrN=G.subErrN+1
   if G.subErrN>3 and G.subErrN%200~=0 then return m end
   local d={'log:subscription error #'..G.subErrN..': '..tostring(m)}
   if dbg and dbg.getinfo then
    pcall(function()
     local lv=2 while lv<8 do local x=dbg.getinfo(lv,'S') if not x or x.what~='C' then break end lv=lv+1 end
     local i=dbg.getinfo(lv,'Slf')
     if i then
      d[#d+1]=' at '..tostring(i.short_src)..':'..tostring(i.currentline)..' (fn '..tostring(i.linedefined)..'-'..tostring(i.lastlinedefined)..')'
      local loc={} for k=1,40 do local n,v=dbg.getlocal(lv,k) if not n then break end loc[#loc+1]=n..'='..describe(v) end
      d[#d+1]=' locals: '..table.concat(loc,', ')
      local up={} if i.func then for k=1,60 do local n,v=dbg.getupvalue(i.func,k) if not n then break end up[#up+1]=n..'='..describe(v) end end
      d[#d+1]=' upvalues: '..table.concat(up,', ')
     end
    end)
   end
   G.log[#G.log+1]=table.concat(d,'')
   return m
  end
  local function wrapArgs(...)
   local n=select('#',...) local a={...}
   for k=1,n do
    if type(a[k])=='function' then
     local f0=a[k]
     a[k]=function(...) local ok,r=xpcall(f0,handler,...) if ok then return r end end
     break
    end
   end
   return unpack(a,1,n)
  end
  for _,name in ipairs({'SubscribeToModel','SubscribeToInputTypeModel','SubscribeToModelThroughElement'}) do
   local real=rawget(E,name)
   -- the subscribe call itself fails too when the data model does not exist (modes WZM left unused: Blood Money's money
   -- balloon markers, MobileBRFultonMarkerContainer.lua:47; more than 100 UI restarts per match, no HUD, 2026-12-17)
   if type(real)=='function' then
    E[name]=function(self,...)
     local ok,r=pcall(real,self,wrapArgs(...))
     if ok then return r end
     G.subFailN=(G.subFailN or 0)+1
     if G.subFailN<=6 or G.subFailN%200==0 then
      local at='' if dbg and dbg.getinfo then pcall(function() local i=dbg.getinfo(4,'Sl') at=' at '..tostring(i.short_src)..':'..tostring(i.currentline) end) end
      G.log[#G.log+1]='log:'..name..' failed #'..G.subFailN..': '..tostring(r):sub(1,120)..at
     end
    end
   end
  end
  rawset(E,'_wzmSubGuard',true)
  G.log[#G.log+1]='log:subscription guard on'
 end
 -- LAN client: LOADOUT.GetMobileFavoriteLoadoutIndex returns nil (the favorites data of a joined player has no
 -- favorite loadout), and MobileIngameLoadoutSelection.lua:80 does arithmetic on it -> the in-game loadout menu fails,
 -- the player cannot spawn (2026-12-02, phone joined to the PC). Default the index to 0, as the host gets. If the menu
 -- was already built broken when this goes in (the in-match LUI builds it before our first tick), build it again.
 local function findElement(pat)
  local found
  local function g(e,k) local ok,v=pcall(function() return e[k] end) if ok then return v end end
  local function walk(e,d)
   if found or not e or d>6 then return end
   if tostring(g(e,'id')):find(pat,1,true) then found=e return end
   local ok,c=pcall(function() return e:getFirstChild() end)
   if not ok then return end
   while c do walk(c,d+1) local ok2,n=pcall(function() return c:getNextSibling() end) c=ok2 and n or nil end
  end
  walk(LUI.primaryRoot,0)
  return found
 end
 function G.favFix(name)
  local L=rawget(_G,'LOADOUT')
  if type(L)~='table' or type(L.GetMobileFavoriteLoadoutIndex)~='function' or rawget(L,'_wzmFavReal') then return end
  local real=L.GetMobileFavoriteLoadoutIndex
  rawset(L,'_wzmFavReal',real)
  L.GetMobileFavoriteLoadoutIndex=function(...) local ok,r=pcall(real,...) if ok and r~=nil then return r end return 0 end
  local ok,r=pcall(real,0)
  G.log[#G.log+1]='log:favorite loadout index guard on (game value '..tostring(ok and r)..')'
  if name=='MobileIngameLoadoutSelection' and ok and r==nil then
   local m=findElement('MobileIngameLoadoutSelection')
   local h=m and m.m_eventHandlers and m.m_eventHandlers.menu_create
   if h then local ok2,e=pcall(h,m,{name='menu_create',controller=0}) G.log[#G.log+1]='log:in-game loadout menu built again: '..tostring(ok2)..(ok2 and '' or (' '..tostring(e))) end
  end
 end
 -- The game's ModeFencePopup ("LOADING... Loading Assets...", modal) sometimes stays over the main menu for good after
 -- the boot (Retroid 2026-12-02 19:49, opened from MobileBootSequenceStatus, MP assets already reported ready): the
 -- menus are then hidden and nothing reacts. Over MainMenuMobile for 10 s while the MP assets are ready -> close it.
 function G.mfTick(name)
  if name~='MainMenuMobile' and name~='ModeFencePopup' then G.mfT=nil return end   -- our top menu is the popup itself
  local fm=LUI.FlowManager.GetFlowManager(LUI.primaryRoot)
  local mi,main for _,m in ipairs(fm and fm.menuInfoStack or {}) do if m.name=='ModeFencePopup' then mi=m elseif m.name=='MainMenuMobile' then main=true end end
  if not mi or not mi.menu or not main then G.mfT=nil return end
  G.mfT=(G.mfT or 0)+1
  if G.mfT<50 then return end
  local ready=false
  pcall(function() for k,v in pairs(Engine) do if tostring(k):find('9258f49f515f97b',1,true) then ready=v() and true or false end end end)
  if not ready then if G.mfT%150==0 then G.log[#G.log+1]='log:mode fence popup still open after '..math.floor(G.mfT/5)..' s, MP assets not ready' end return end
  local ok,err=pcall(function() LUI.FlowManager.RequestLeaveMenu(mi.menu) end)
  G.log[#G.log+1]='log:mode fence popup closed after '..math.floor(G.mfT/5)..' s'..(ok and '' or (' (failed: '..tostring(err)..')'))
  G.mfT=nil
 end
 -- ===== [leavefix] (2026-12-10) LEAVE GAME that does nothing (BR host, mostly the 2nd+ match of a session) =========
 -- The pause menu's LEAVE GAME (EndGameUtils.lua:108 leaveGameButtonAction) calls Engine[#xf0a98e9884853762](stop, why)
 -- with stop = not <we host the lobby>. For the host (every local match) stop is false: 0x20e5954 only takes the local
 -- player out of the lobby party, and the match exit follows from that. From the second match of a session on (Lab
 -- start re-creates the lobby, the party leave no longer ends the match) the popup closed and the match went on
 -- (Retroid: Rebirth 1st leave fine, 2nd stuck every time; A55 player log 2026-12-08). stop = true (0x20e5788:
 -- "hostmigration_start" / "disconnect" queued in the command buffer) always gets out, back to a working main menu.
 -- A working leave replaces this Lua state within ~1 s; if this state still sees the match 4 s after a party leave,
 -- the stop-server leave is sent once.
 -- [lobbykeep] (2026-12-13) a guest's way out of a finished match: RETURN TO MENU on the match summary (the summary skip
 -- presses it by itself after 2 s) runs the game's leave, Engine[#xf0a98e9884853762](true) = 0x20e5788, which leaves BOTH
 -- parties before it queues "disconnect": the guest dropped out of the host's lobby after every match. Queuing only
 -- "disconnect" does not help: on the Retroid that took the lobby party down too. So a guest in an online lobby does not
 -- leave a finished match at all: it waits for the host, whose return to the menu ends the match for everyone, and stays
 -- in the lobby. If the match is still up 20 s later (host gone / stuck on its summary), the game's own leave runs
 -- (G.leaveTick). The host's leave (stop = false, 0x20e5954) is untouched: its lobby party stays up through it (Retroid).
 -- Leaving a match that is still being played (LEAVE GAME) is the game's own leave as before. G.lkOff=true turns it off.
 function G.lobbyGuestWaits()
  if G.lkOff then return false end
  local cfg=type(G.cfg)=='table' and G.cfg or {}
  if tonumber(cfg.lobby_act)~=1 or tonumber(cfg.lobby_host)==1 then return false end
  local over=false pcall(function() over=DataSources.inGame.MP.match.matchOver:GetValue(0)==true end)
  if not over then return false end
  return G.lobbyRole()=='guest'
 end
 function G.lobbyKeepLeave(stop,why)
  if not stop or not G.lobbyGuestWaits() then return false end
  if not G.lkWait then
   G.lkWait=G.scN or 0
   G.log[#G.log+1]='log:lobby: match over: waiting for the host instead of leaving (stays in the lobby; '..tostring(why)..')'
  end
  return true
 end
 -- in somebody else's match (the party flags the native guest code goes by)? then the host's name, '' = not known
 function G.leaveGuest()
  local c=type(G.cfg)=='table' and G.cfg or {}
  return tostring(c.lobby_mem or ''):match('^guest|([^|]*)') or (tonumber(c.lobby_act)==1 and tonumber(c.lobby_host)==0 and '') or nil
 end
 function G.leaveTick()
  local E=rawget(_G,'Engine') if type(E)~='table' then return end
  if not G.lvWrapped then
   G.lvWrapped=true
   local key,orig for k,v in pairs(E) do if tostring(k):find('f0a98e9884853762',1,true) then key,orig=k,v end end
   if not key or type(orig)~='function' then return end
   G.lvOrig=orig
   rawset(E,key,function(stop,why,...)
    if not G.lkDone then local ok,kept=pcall(G.lobbyKeepLeave,stop,why) if ok and kept then return end end   -- [lobbykeep]
    -- [guestleave] left a raid that is still on, on purpose: a guest loses what they carry too, like the host (the runtime tells it
    -- apart from a lost connection by this note). G.lpFor = the question "Are you sure you want to leave?" was open until now
    local raid=G.raid and not G.raid.shown and (not stop or G.lpFor~=nil)
    if raid and not G.lvHold then G.pending[#G.pending+1]='dmzq' end
    if G.lvHold then return end
    local h=(not stop or raid) and G.leaveGuest()
    if h and (h~='' or raid) then   -- a guest leaves on purpose: no "the host left the lobby" on the menu. The match can be gone within 0.1 s, before
     if h~='' then G.pending[#G.pending+1]='lan:lobby_mem=left|'..h end G.lvHold={at=G.scN or 0,why=why,stop=stop and true or false} return end   -- the notes are read: they go first (G.leaveTick)
    if not stop and not G.lvDone then G.lvAt=G.scN or 0;G.lvWhy=tostring(why) end
    return orig(stop,why,...)
   end)
  end
  if G.lvHold and (G.scN or 0)-G.lvHold.at>=2 then   -- the notes of the tick before are read: now the game's own leave
   local h,ig=G.lvHold,false pcall(function() ig=CONDITIONS.InGame() and true or false end)
   G.lvHold=nil
   if ig then
    if not G.lvDone then G.lvAt=G.scN or 0;G.lvWhy=tostring(h.why) end
    local ok,err=pcall(G.lvOrig,h.stop,h.why)
    if not ok then G.log[#G.log+1]='log:leave: the game\'s own leave failed: '..tostring(err) end
   end
  end
  if G.lkWait and not G.lkDone and (G.scN or 0)-G.lkWait>=100 then   -- [lobbykeep] the host has not ended the match in 20 s
   local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end)
   G.lkWait=nil
   if ig then
    G.lkDone=true
    G.log[#G.log+1]='log:lobby: the host did not end the match within 20 s: the game\'s own leave (out of the lobby)'
    local ok,err=pcall(G.lvOrig,true,'StopServerAndLeave')
    if not ok then G.log[#G.log+1]='log:lobby: the game\'s own leave failed: '..tostring(err) end
   end
  end
  if G.lvAt and not G.lvDone and (G.scN or 0)-G.lvAt>=20 then
   local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end)
   G.lvAt=nil
   if ig then
    G.lvDone=true
    G.log[#G.log+1]='log:leave: still in the match 4 s after LEAVE GAME ('..tostring(G.lvWhy)..'): stop-server leave sent'
    local ok,err=pcall(G.lvOrig,true,'StopServerAndLeave')
    if not ok then G.log[#G.log+1]='log:leave: stop-server leave failed: '..tostring(err) end
   end
  end
 end
 -- [leavepad] (2026-12-23) "Are you sure you want to leave?" (popup_leave_game) with a controller: the game (PopupsUtils) gives
 -- the focus to the first button, CANCEL, but draws the last one, LEAVE GAME, highlighted, so A only closed the question. The
 -- highlighted button gets the focus. In a raid that is still on, the question also says what leaving costs, to a
 -- guest too [guestleave].
 function G.leavePopup(top)
  if not top or top.name~='popup_leave_game' then G.lpFor=nil G.lpBtn=nil return end
  local m=top.menu local gp=m and m.GenericPopup
  if not gp or G.lpFor==m then return end
  G.lpFor=m
  local r=G.raid
  if r and not r.shown and gp.Message then
   local op=false pcall(function() local d=G.dops() op=d.s[d.a+1].st==2 end)
   gp.Message:setText('Are you sure you want to leave?\n'..(op and 'Your operator is killed in action. ' or '')..'Everything you carry that is not insured is lost.')
  end
  for _,id in ipairs({'YesNoButtons','ButtonList'}) do
   local l,c={},gp[id] and gp[id]:getFirstChild()
   while c do if tostring(c.id):find('^button_%d') then l[#l+1]=c end c=c:getNextSibling() end
   if #l>1 then
    local b=l[#l] G.lpBtn=b
    if l[1]:isInFocus() then
     l[1]:processEvent({name='lose_focus',controller=0}) b:processEvent({name='gain_focus',controller=0})
     G.log[#G.log+1]='log:leave: the question is open, LEAVE GAME has the focus ('..tostring(b:isInFocus() and not l[1]:isInFocus())..')'
    end
    return
   end
  end
 end
 -- [ping] (2026-12-13, user: "add ping time to the online lobby selection and inside the match") in a match with other
 -- players over the internet (wzmnet.c carrier, cfg.net_rtt / net_host_rtt, measured every 2 s): "PING 42 MS" top right.
 -- A guest sees its host's ping; the host (or a guest that joined without the list) the ping of every other player.
 -- Nothing on the home-network path without INTERNET (no carrier there) or with players on builds without [ping].
 G.pingColor=G.pingColor or function(ms) return ms<80 and 0x78e678 or ms<150 and 0xffd25a or 0xff6e6e end
 function G.pingText(cfg)
  if type(cfg)~='table' or tonumber(cfg.net_p2p)~=1 then return nil end
  local h=tonumber(cfg.net_host_rtt) or -1
  if h>=0 then return {h} end
  local l={} for ms in tostring(cfg.net_rtt or ''):gmatch('=(%d+)') do l[#l+1]=tonumber(ms) end
  if #l==0 then return nil end
  table.sort(l) while #l>4 do table.remove(l) end
  return l
 end
 function G.pingClose() local o=G.pingBox G.pingBox=nil if o and o.root then pcall(function() o.root:RemoveFromParent() end) end end
 function G.pingTick(cfg)
  local root=LUI.primaryRoot
  local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end)
  local l=ig and root and G.pingText(cfg) or nil
  if not l or (type(cfg)=='table' and tonumber(cfg.ping_show)==0) then if G.pingBox then G.pingClose() end return end
  local o=G.pingBox
  if not o or o.parent~=root then
   G.pingClose()
   local W,H=300,40
   local r=LUI.UIElement.new() r.id='WZMPingBox'
   r:SetAnchorsAndPosition(1,0,0,1,-(W+18)*_1080p,-18*_1080p,(18+(G.android and 0 or 0))*_1080p,(18+H)*_1080p)
   local bg=LUI.UIImage.new() bg:SetAnchorsAndPosition(0,0,0,0,0,0,0,0) bg:SetRGBFromInt(0) bg:SetAlpha(0.45) r:addElement(bg)
   local e=LUI.UIText.new() e:SetAnchorsAndPosition(0,0,0,1,8*_1080p,-10*_1080p,8*_1080p,(8+24)*_1080p)
   e:SetFont(FONTS.GetFont(FONTS.PrimaryBold.File)) e:SetFontSize(24*_1080p) e:SetAlignment(LUI.Alignment.Right)
   r:addElement(e)
   root:addElement(r)
   o={root=r,text=e,parent=root,tv='',tc=-1} G.pingBox=o
  end
  local last,c=nil,root:getFirstChild() while c do last=c c=c:getNextSibling() end
  if last~=o.root then pcall(function() o.root:RemoveFromParent() root:addElement(o.root) end) end
  local parts={} for _,ms in ipairs(l) do parts[#parts+1]=tostring(math.floor(ms)) end
  local s='PING '..table.concat(parts,' / ')..' MS'
  if s~=o.tv then o.tv=s o.text:setText(s) end
  local col=G.pingColor(l[#l]) if col~=o.tc then o.tc=col pcall(o.text.SetRGBFromInt,o.text,col) end
 end
 -- [perfov] PERFORMANCE OVERLAY on Android (2026-12-11; the PC draws its own in runtime/shims_window.c): the lines and the
 -- frame-time graph from wzm_android.js ([perfov]: cfg.ov_on 1 FPS only / 2 full, ov_lines {{text,color},...},
 -- ov_graph = the newest frame times in ms, ov_target = the frame time aimed at). A box in a corner of LUI.primaryRoot,
 -- kept its last (topmost) child, so it shows over the menus and the match HUD. Rebuilt when its shape changes.
 do
  local GN=60   -- graph bars
  function G.ovClose() local o=G.ov;G.ov=nil if o and o.root then pcall(function() o.root:RemoveFromParent() end) end end
  function G.ovInGame() local v=false pcall(function() v=CONDITIONS.InGame() and true or false end) return v end
  function G.ovMapOpen(root)   -- the big map / scoreboard page (multiplayer has another, empty child there all the time)
   local function kid(e,id) local c=e and e:getFirstChild() while c do if tostring(c.id)==id then return c end c=c:getNextSibling() end end
   return kid(kid(root,'ScoreboardLayer'),'TouchScoreboardMenuContainer')~=nil
  end
  function G.ovTick(cfg)
   if not G.android then return end
   local root=LUI.primaryRoot
   local mode=type(cfg)=='table' and tonumber(cfg.ov_on) or 0
   if (mode~=1 and mode~=2) or type(cfg.ov_lines)~='table' or not root then if G.ov then G.ovClose() end return end
   local lines=cfg.ov_lines
   local graph=(mode==2 and type(cfg.ov_graph)=='table') and cfg.ov_graph or nil
   local sc=math.max(0.6,math.min(1.6,(tonumber(cfg.overlay_size) or 100)/100))
   local pos=tonumber(cfg.overlay_pos) or 0
   local op=math.max(0,math.min(1,(tonumber(cfg.overlay_opacity) or 60)/100))
   local n=#lines
   -- [ovtouch] TOP RIGHT (the default) is where the touch HUD has the minimap, pause, # and inspect: all of them were hidden.
   -- In a match with the touch HUD the box goes to the free strip on the left, under the squad list and above the left fire
   -- button (270 to 500 of 1080), smaller if it has to be; it is away while the big map or the backpack is open.
   local strip=pos==1 and cfg.hud_style=='mobile' and G.ovInGame()
   if strip then
    local h0=20+n*26+(graph and 80 or 0)
    sc=math.min(sc,230/h0)
    if G.bagO or G.ovMapOpen(root) then if G.ov then G.ovClose() end return end
   end
   -- the OPERATORS page has its SKINS column there: the box goes to the free place on the left, between the tabs (to 170 of
   -- 1080) and the name (from 568), and stays left of the figure. The FINISHERS page has no free place, it stays there.
   local ops=pos==1 and not strip and G.opRoot and type(G.op)=='table' and G.op.mode~='fin'
   if ops then sc=math.min(sc,0.85,370/(20+n*26+(graph and 80 or 0))) end
   local fh,gap,pad=22*sc,4*sc,10*sc
   local W=(mode==2 and 560 or 300)*sc
   local gh=graph and 70*sc or 0
   local H=pad*2+n*(fh+gap)+(graph and gh+pad or 0)
   local sig=table.concat({mode,n,pos,sc,op,graph and 1 or 0,strip and 1 or ops and 2 or 0},'|')
   local o=G.ov
   if not o or o.sig~=sig or o.parent~=root then
    G.ovClose()
    o={sig=sig,parent=root,texts={},tv={},tc={},bars={}}
    local r=LUI.UIElement.new();r.id='WZMPerfOverlay'
    local m=18*sc
    local right=(pos==1 or pos==3);local bottom=(pos==2 or pos==3)
    local x1=right and -(m+W) or m;local y1=bottom and -(m+H) or m
    if strip then right=false;x1,y1=60,270 elseif ops then right=false;x1,y1=60,186 end
    r:SetAnchorsAndPosition(right and 1 or 0,right and 0 or 1,bottom and 1 or 0,bottom and 0 or 1,x1*_1080p,(x1+W)*_1080p,y1*_1080p,(y1+H)*_1080p)
    local function box(x,y,w,h,col,a)
     local e=LUI.UIImage.new();e:SetAnchorsAndPosition(0,1,0,1,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
     e:SetRGBFromInt(col);e:SetAlpha(a);r:addElement(e);return e
    end
    if op>0 then box(0,0,W,H,0,op) end
    for i=1,n do
     local e=LUI.UIText.new();local y=pad+(i-1)*(fh+gap)
     e:SetAnchorsAndPosition(0,1,0,1,pad*_1080p,(W-pad)*_1080p,y*_1080p,(y+fh)*_1080p)
     e:SetFont(FONTS.GetFont(FONTS.PrimaryBold.File));e:SetFontSize(fh*_1080p);e:SetAlignment(LUI.Alignment.Left)
     r:addElement(e);o.texts[i]=e
    end
    if graph then
     local gy=pad+n*(fh+gap)+pad/2;local gw=W-2*pad
     o.g={x=pad,y=gy,w=gw,h=gh}
     box(pad,gy,gw,gh,0,math.max(0.25,op*0.6))
     for _,ms in ipairs({16.7,33.3}) do box(pad,gy+gh-gh*ms/50,gw,math.max(1,1.5*sc),0x5a5a5a,0.9) end   -- 60 / 30 fps
     local bw=gw/GN
     for i=1,GN do o.bars[i]=box(pad+(i-1)*bw,gy+gh-1,math.max(1,bw-1.5*sc),1,0x78e678,0) end
    end
    root:addElement(r);o.root=r;G.ov=o
   end
   -- stay the last (topmost) child: menus, popups and the HUD are added later
   local last,c=nil,root:getFirstChild() while c do last=c;c=c:getNextSibling() end
   if last~=o.root then pcall(function() o.root:RemoveFromParent();root:addElement(o.root) end) end
   for i=1,n do
    local l=lines[i];local t=o.texts[i]
    if t and type(l)=='table' then
     local s=tostring(l[1] or '');if o.tv[i]~=s then o.tv[i]=s;t:setText(s) end
     local col=tonumber(l[2]) or 0xebebeb;if o.tc[i]~=col then o.tc[i]=col;pcall(t.SetRGBFromInt,t,col) end
    end
   end
   if graph and o.g then
    local g=o.g;local bw=g.w/GN;local k=#graph;local tgt=tonumber(cfg.ov_target) or 16.7
    for i=1,GN do
     local e=o.bars[i];local v=tonumber(graph[k-GN+i])
     if v then
      local ms=math.min(50,v);local h=math.max(1,g.h*ms/50);local x=g.x+(i-1)*bw
      e:SetAnchorsAndPosition(0,1,0,1,x*_1080p,(x+math.max(1,bw-1.5))*_1080p,(g.y+g.h-h)*_1080p,(g.y+g.h)*_1080p)
      e:SetRGBFromInt(v<=tgt*1.15 and 0x78e678 or v<=tgt*2 and 0xffd25a or 0xff6e6e);e:SetAlpha(1)
     else e:SetAlpha(0) end
    end
   end
  end
 end
 -- [botrarity] (2026-12-15, Luka: bots with higher difficulty use rarer blueprints and skins, Warzone and multiplayer).
 -- The native side (runtime/bot_rarity.inc, Android br_director.c) picks; this sends it the data the loot APIs have,
 -- once per game session (cfg.bots_have tells what it already has):
 --  * blueprints with a known rarity (LOOT.GetItemQualityWithID 0..4), and for guns without any of those the console
 --    blueprints without a rarity ('u', used for the harder bots only), as full weapon names "<root>_mp+<attachment>|<variation>+...+loot<variantID>", "bots:bp0" / "bots:bp=q<name>;..." /
 --    "bots:bpok";
 --  * operatorskins.csv rows: team of the bot operator (a = allies, x = axis: operators.csv column 3 superfaction 0 / 1;
 --    - = no bot operator: operators.csv column 8 set and project column 32 mgl, as teams.gsc filters them) and the column-20 "bot skin" flag
 --    per level 0..4: 0 = the game's own flags, 1 = those + uncommon, 2 = uncommon + rare, 3 = rare + epic, 4 = epic
 --    (an operator without a skin of the level keeps its rarest, or for 0 / 1 its own flagged ones).
 function G.brBuild()
  local lab=rawget(_G,'ProjectWZMLocalCustomization')
  if type(lab)~='table' or not lab.blueprintIdSet then return nil end
  local ids=lab.blueprintIdSet() if type(ids)~='table' or next(ids)==nil then return nil end
  local out,bp={'bots:bp0'},{}
  local all,rated={},{}   -- unrated blueprints ('u') only for guns that have no rated one
  for id in pairs(ids) do
   local ok,q=pcall(LOOT.GetItemQualityWithID,LOOT.itemTypes.WEAPON,id) q=ok and tonumber(q) or -1
   local ok2,t=pcall(WEAPON.GenerateWeaponTableFromID,0,id)
   if ok2 and type(t)=='table' and type(t.weapon)=='string' then all[#all+1]={q=q,t=t} if q>=0 and q<=4 then rated[t.weapon]=true end end
  end
  for _,e in ipairs(all) do
   local q,t=e.q,e.t
   if (q>=0 and q<=4) or not rated[t.weapon] then
    if not t.weapon:find('_me_',1,true) and tonumber(t.variantID) then
     local atts={}
     if type(t.attachments)=='table' then for _,a in pairs(t.attachments) do
      if type(a)=='table' and type(a.ref)=='string' and a.ref~='' and a.ref~='none' then atts[#atts+1]=a.ref..(tonumber(a.variantID) and ('|'..tonumber(a.variantID)) or '') end end end
     table.sort(atts)
     local s=t.weapon..'_mp' for _,a in ipairs(atts) do s=s..'+'..a end s=s..'+loot'..tonumber(t.variantID)
     if #s<318 and not s:find('[;:\n]') then bp[#bp+1]=((q>=0 and q<=4) and tostring(q) or 'u')..s end
    end
   end
  end
  table.sort(bp)
  local cur,len={},0
  for _,e in ipairs(bp) do if len+#e>8000 then out[#out+1]='bots:bp='..table.concat(cur,';') cur,len={},0 end cur[#cur+1]=e len=len+#e+1 end
  if #cur>0 then out[#out+1]='bots:bp='..table.concat(cur,';') end
  out[#out+1]='bots:bpok'
  -- skins
  local rows for k,v in pairs(StringTable) do if tostring(k):find('fd4e49a34dd43ae',1,true) then rows=v end end
  local rd=CSV.ReadRowWithFileAndColumns
  if rows and rd and CSV.operators and CSV.operatorSkins then
   local of,sf=CSV.operators.file,CSV.operatorSkins.file
   local ops={}
   for i=0,rows(of)-1 do local r=rd(of,i,{ref=1,sf=3,flag=8,proj=32})
    if r and type(r.ref)=='string' and r.ref~='' and (tonumber(r.flag) or 0)~=0 and (r.proj=='mgl' or r.proj=='shared_iw9_t10') then
     -- the team as teams.gsc gives it: superfaction (column 3) 0 = allies, else axis
     ops[r.ref]={f=(tonumber(r.sf) or 0)==0 and 'a' or 'x',rows={}} end end
   local n=rows(sf) local fac,q,orig={},{},{}
   for i=0,n-1 do fac[i]='-' local r=rd(sf,i,{ref=1,op=2,bot=20})
    -- ([hiddenops] the added skins stay out: bots keep to the game's own)
    if r and type(r.op)=='string' and ops[r.op] and not (G.HIDSKINS and G.HIDSKINS[r.ref]) then local op=ops[r.op]
     fac[i]=op.f local ok,qq=pcall(LOOT.GetItemQuality,LOOT.itemTypes.OPERATOR_SKIN,r.ref) q[i]=ok and tonumber(qq) or 0
     orig[i]=(tonumber(r.bot) or 0)~=0 op.rows[#op.rows+1]=i end end
   local want={function(i) return orig[i] end,function(i) return orig[i] or q[i]==1 end,function(i) return q[i]==1 or q[i]==2 end,
    function(i) return q[i]==2 or q[i]==3 end,function(i) return q[i]>=3 end}
   local fl={} for lv=1,5 do fl[lv]={} for i=0,n-1 do fl[lv][i+1]='0' end end
   for _,op in pairs(ops) do
    for lv=1,5 do local any=false
     for _,i in ipairs(op.rows) do if want[lv](i) then fl[lv][i+1]='1' any=true end end
     if not any and #op.rows>0 then   -- fallback: the operator's own bot skins (easy levels) or its rarest (hard levels)
      local mx=-1 for _,i in ipairs(op.rows) do if q[i]>mx then mx=q[i] end end
      for _,i in ipairs(op.rows) do if (lv<=2 and orig[i]) or (lv>2 and q[i]==mx) then fl[lv][i+1]='1' any=true end end
      if not any then for _,i in ipairs(op.rows) do fl[lv][i+1]='1' end end
     end
    end
   end
   local fs={} for i=0,n-1 do fs[i+1]=fac[i] end
   local s='bots:sk='..n..':'..table.concat(fs) for lv=1,5 do s=s..':'..table.concat(fl[lv]) end
   out[#out+1]=s
  end
  G.log[#G.log+1]='log:bot rarity data: '..#bp..' blueprints, '..#out..' lines'
  return out
 end
 -- "bots:lv=<skin level>:<your side>:<other side>" for the next match, sent when it changes. Levels 0..4: multiplayer
 -- RECRUIT..VETERAN, REALISTIC = 4 (your side = the bots on the host's team); Warzone: the BR difficulty, ELITE = 4.
 -- The skin level is the higher one (the game's bot skin lists are one for both teams).
 function G.brLevel()
  local lab=rawget(_G,'ProjectWZMLocalCustomization') if type(lab)~='table' then return nil end
  local map=tostring(lab.selectedMap or '')
  if map:find('verdansk',1,true) or map:find('escape4',1,true) then local b=math.max(0,math.min(4,tonumber(lab.brDifficulty) or 4)) return b,b,b end
  if lab.botDifficultyAllies==nil and lab.botDifficultyOpponents==nil and lab.botDifficulty==nil then return nil end   -- not loaded yet
  local function lv(d) d=tonumber(d) or 0 if d==5 then return 4 end return math.max(0,math.min(3,d)) end
  local base=lab.botDifficulty or 0
  local a,o=lv(lab.botDifficultyAllies or base),lv(lab.botDifficultyOpponents or base)
  return math.max(a,o),a,o
 end
 function G.brTick(cfg,name)
  -- only from the menus (a match's own Lua state does not have the menu's choices)
  do local ig=true pcall(function() ig=CONDITIONS.InGame() and true or false end)
     if not ig and name=='MainMenuMobile' then local ok,l,a,o=pcall(G.brLevel)
      if ok and l then local v=l..':'..a..':'..o if v~=G.brLvSent then G.brLvSent=v G.pending[#G.pending+1]='bots:lv='..v end end end end
  if G.brQ and #G.brQ>0 then local sent=0
   while #G.brQ>0 and (sent==0 or sent+#G.brQ[1]<16000) do local l=table.remove(G.brQ,1) G.pending[#G.pending+1]=l sent=sent+#l end return end
  if G.brSent or name~='MainMenuMobile' or not G.unlocked or type(cfg)~='table' or type(cfg.bots_have)~='table' then return end
  if (tonumber(cfg.bots_have.bp) or -1)>=0 and (tonumber(cfg.bots_have.sk) or 0)>0 then G.brSent=true return end
  -- the blueprint list fills a few seconds after the profile (defaultLua retries every 2 s): try every 2 s for a minute
  G.brTick_n=(G.brTick_n or 0)+1 if G.brTick_n%10~=1 then return end
  G.brTries=(G.brTries or 0)+1 if G.brTries>30 then G.brSent=true G.log[#G.log+1]='log:bot rarity data: no blueprint list' return end
  local ok,q=pcall(G.brBuild)
  if ok and q then G.brQ=q G.brSent=true elseif not ok then G.log[#G.log+1]='log:bot rarity data error '..tostring(q) end
 end
 -- [moremodes] DMZ (BR sub-mode "dmz"): LUIRoot.lua:1783 reads a global table DMZ that 3.10 mobile never defines; the
 -- error restarts the whole in-match UI (hundreds of times, no HUD, red screen; 2026-12-17). A stand-in answers every
 -- field and every call with another stand-in (an empty list for ipairs; Is/Has/Can/Should... calls give false); the
 -- first 40 names asked for go to the log (DMZ.GetActivePMCMissions, DMZ.IsTeamAssimilationEnabled).
 function G.dmzStub()
  if rawget(_G,'DMZ')~=nil then return end
  local seen,n={},0
  local function px(path)
   return setmetatable({},{__index=function(_,k)
     local p=path..'.'..tostring(k)
     if not seen[p] and n<40 then seen[p]=true n=n+1 G.log[#G.log+1]='log:DMZ stand-in asked for '..p end
     return px(p) end,
    __call=function()
     local last=path:match('[^.]*$') or ''
     if last:match('^Is') or last:match('^Has') or last:match('^Can') or last:match('^Should') then return false end
     return px(path..'()') end,__len=function() return 0 end})
  end
  rawset(_G,'DMZ',px('DMZ'))
  -- a HUD that starts again in the middle of a raid builds the toasts of the real DMZ (InitLayer: PMCMissionProgressSplash),
  -- whose modules 3.10 mobile does not have: the error threw the new HUD away, again and again, no HUD and no result page
  -- (r406, 2026-12-19). It counts as loaded here, and the builder's list has an empty element for it.
  local mb=rawget(_G,'MenuBuilder')
  local _,list if mb and mb.BuildRegisteredType then _,list=debug.getupvalue(mb.BuildRegisteredType,1) end
  if type(list)=='table' then
   local function empty() local e=LUI.UIElement.new() e.id='WZMMissing' e:SetAlpha(0) return e end
   for _,n in ipairs({'PMCMissionProgressSplash','pmcmissionprogresssplash'}) do if not rawget(list,n) then list[n]=empty end end
   pcall(function() local m='ui.generated.widgets.ingame.mp.dmz.pmcmissionprogresssplash' if not package.loaded[m] then package.loaded[m]=true end end)
  else G.log[#G.log+1]='log:DMZ: no list of widgets ('..type(list)..')' end
  G.log[#G.log+1]='log:DMZ stand-in on'
 end
 function G.tick(cfg,toggle,probe)
  local lui=rawget(_G,'LUI')
  if not lui or not lui.primaryRoot or not lui.FlowManager or not rawget(_G,'FONTS') or not rawget(_G,'_1080p') then return '' end
  G.tkN=(G.tkN or 0)+1
  if G.frameInstall then pcall(G.frameInstall) end
  if G.tsInstall then pcall(G.tsInstall) end
  if G.subGuard then pcall(G.subGuard) end
  if G.dmzStub then pcall(G.dmzStub) end
  G.step='top'
  local top=topMenu()
  local name=top and top.name
  G.topName=name
  do local ok,err=pcall(G.leavePopup,top) if not ok and not G.lpErr then G.lpErr=true G.log[#G.log+1]='log:leave: question: '..tostring(err) end end
  if G.favFix then pcall(G.favFix,name) end
  if G.mfTick then pcall(G.mfTick,name) end
  if name~=G.lastName then G.lastName=name;G.log[#G.log+1]='log:menu='..tostring(name)end
  -- the game's content install (CDNInstallMenu): stay out of it completely. Our menu code (content-pack polls via CDNI,
  -- UI work) faulted natively there on some phones (Z Flip 7) and left the download stuck; the launcher page shows
  -- the game's own install progress anyway
  if name=='CDNInstallMenu' then G.step='install'
   local out={} for _,l in ipairs(G.log) do out[#out+1]=l end for _,l in ipairs(G.pending) do out[#out+1]=l end
   G.log={};G.pending={} return table.concat(out,'\n') end
  if type(cfg)=='table' then G.bo6In=tonumber(cfg.bo6_on)==1 end   -- [bo6vd] from the first tick on (G.cfg comes later)
  if not G.overlay and #G.pending==0 and type(cfg)=='table' then G.cfg=cfg end
  -- [w452] UI reload (2026-12-22): the game reads its operator list once per menu Lua state, and our zones (the BO6
  -- operators) load after that. Once they are in (w452ui=1 from the native side) ask for one UI reload, on the main menu
  -- only (never in a match, nothing of ours open): the native side sets the engine's own UI-restart request, the one the
  -- UI frame (0x1cb8460) acts on, the same restart as after a menu error but without one. The new Lua state reads the
  -- full list; the native side then moves to 2, so it never repeats
  if type(cfg)=='table' and cfg.w452ui==1 and not G.w452rl and name=='MainMenuMobile' and not G.overlay and #G.pending==0
   and not G.bo6Busy() then   -- not in a lobby or while a match starts: the match brings a new state anyway
   G.w452wait=(G.w452wait or 0)+1
   if G.w452wait>=3 then G.w452rl=true G.log[#G.log+1]='log:w452 UI reload asked' G.log[#G.log+1]='w452:uireload' end
  end
  -- Android: MAIN MENU STYLE switched to mobile -> take the PC hub down
  if G.android and type(G.cfg)=='table' then
   local eff=G.cfg.menu_style
   if eff=='mobile' and G.pcStyleEff=='pc' and G.pcRoot then local m=G.pcFor pcall(G.pcUnhub) if G.nfUnpinTag then pcall(G.nfUnpinTag,'pcload') end if G.pcUnhubFix then pcall(G.pcUnhubFix,m) end end
   G.pcStyleEff=eff
  end
  if type(cfg)=='table' and cfg.player_name then G.pname=cfg.player_name end
  -- key bindings changed or a capture started / ended (native side): show the new state on the open page
  if G.overlay and type(cfg)=='table' and cfg.kb_gen~=G.kbgen then
   G.kbgen=cfg.kb_gen
   for k,v in pairs(cfg) do if type(k)=='string' and (k:sub(1,3)=='kb_' or k:sub(1,4)=='num_') then G.cfg[k]=v end end
   for _,k in ipairs({'mw_sensitivity','ads_multiplier','mouse_sensitivity_y','mouse_dpi'}) do G.cfg[k]=cfg[k] end   -- a typed number was saved
   if G.gfxHasKb and G.gfxHasKb() then G.close();G.open(G.parent) end
  elseif type(cfg)=='table' then G.kbgen=cfg.kb_gen end
  -- in a match, any menu on top (pause, loadout, map...) or this page frees the mouse; the bare HUD captures it
  do local ig=false; pcall(function() ig=CONDITIONS.InGame() and true or false end)
     local se=false if ig and name==nil and not G.android then pcall(function() se=G.seSummary()~=nil end) end   -- squad out: SPECTATE / MAIN MENU
     local open=(G.overlay~=nil or (ig and name~=nil) or se or G.bagO or G.raidO) and 1 or 0
     if open~=G.menuOpen then G.menuOpen=open;G.pending[#G.pending+1]='set:menu_open='..open end
     if not G.android then local bag=0 if ig then pcall(function() local sv=rawget(_G,'WZMSurvival') local l,w=G.bagLayer() if l or (sv and sv.active and sv.active()) then bag=w and 2 or 1 end end) end
      if bag~=G.bagMode then G.bagMode=bag;G.pending[#G.pending+1]='set:bag_mode='..bag end end end
  -- after the profile is loaded: in the lobby, or in a match (which has its own Lua state)
  if not G.unlocked then
   local inGame=false
   pcall(function() inGame=CONDITIONS.InGame() and true or false end)
   if name=='MainMenuMobile' or inGame then pcall(G.unlock,cfg) end
  end
  G.step='watch'
  pcall(G.watch)
  G.step='menus'
  -- custom perk packages (our perk pickers): the mobile build resets any loadout on a custom package (index 5..9) to a
  -- default one (LOADOUT.MobileValidatePerkPackage, called from PERK.GetPerkPackageData); keep the loadout's package
  do local LO=rawget(_G,'LOADOUT')
     if type(LO)=='table' and LO.MobileValidatePerkPackage and LO.MobileValidatePerkPackage~=G.mvpKeep then
      G.mvpKeep=function() end
      pcall(rawset,LO,'MobileValidatePerkPackage',G.mvpKeep)
     end end
  if name=='MainMenuMobile' and not (type(cfg)=='table' and tonumber(cfg.hub_full)==1) then pcall(G.hideHub,top) end
  pcall(G.nfReport)
  if G.brTick then pcall(G.brTick,cfg,name) end   -- [botrarity]
  -- the background picture drawn by the renderer behind the 3D operator ([ui] menu_bg_live, runtime/shims_vulkan.c):
  -- on every menu screen (main menu, loadouts, gunsmith, operators, barracks ...), never in a match
  do local inMatch=false pcall(function() inMatch=CONDITIONS.InGame() and true or false end)
     local live=type(G.cfg)=='table' and tonumber(G.cfg.menu_bg)==1 and tonumber(G.cfg.menu_bg_scene)~=0 and not inMatch and true or false
     if live~=G.mbgLive then G.mbgLive=live;G.cmd('menu_bg_live',live and 1 or 0) end end
  G.tickTop,G.tickName=top,name   -- [dmzop] for G.dbTick
  if name=='MainMenuMobile' and not (type(G.cfg)=='table' and G.cfg.menu_style=='mobile') then local ok,err=pcall(G.pcHub,top) if not ok and not G.pcErr then G.pcErr=true;G.log[#G.log+1]='log:pc main menu error '..tostring(err) end end
  if G.scTick then local ok,err=pcall(G.scTick) if not ok and G.scErr~=tostring(err) then G.scErr=tostring(err);G.log[#G.log+1]='log:start error '..tostring(err) end end   -- (2026-12-05) START MATCH phases
  pcall(G.bo6Tick,cfg,name)   -- [bo6onoff]
  if G.lobbyTick then local ok,err=pcall(G.lobbyTick,cfg,name) if not ok and G.lobbyErrLast~=tostring(err) then G.lobbyErrLast=tostring(err);G.log[#G.log+1]='log:lobby error '..tostring(err) end end   -- [lobby]
  if G.sideTick and type(G.cfg)=='table' and G.unlocked then local ok,err=pcall(G.sideTick) if not ok and G.sideErr~=tostring(err) then G.sideErr=tostring(err);G.log[#G.log+1]='log:side error '..tostring(err) end end   -- [side]
  do local ok,err=pcall(G.statTick,cfg,name) if not ok and G.stErrLast~=tostring(err) then G.stErrLast=tostring(err);G.log[#G.log+1]='log:combat record error '..tostring(err) end end
  if G.leaveTick then local ok,err=pcall(G.leaveTick) if not ok and G.lvErr~=tostring(err) then G.lvErr=tostring(err);G.log[#G.log+1]='log:leave error '..tostring(err) end end   -- (2026-12-10) LEAVE GAME fallback
  if G.aarSkipTick and not G.raidO then local ok,err=pcall(G.aarSkipTick) if not ok and G.aarSkipErr~=tostring(err) then G.aarSkipErr=tostring(err);G.log[#G.log+1]='log:summary skip error '..tostring(err) end end   -- (2026-12-10) no match summary
  do local ok,err=pcall(G.loTick,top,name) if not ok and G.loErrLast~=tostring(err) then G.loErrLast=tostring(err);G.log[#G.log+1]='log:pc loadouts error '..tostring(err) end end
  do local ok,err=pcall(G.gsTick,top,name) if not ok and G.gsErrLast~=tostring(err) then G.gsErrLast=tostring(err);G.log[#G.log+1]='log:pc gunsmith error '..tostring(err) end end
  -- LAN PLAY: the button on the main menu, the found-games list, and the open page follows lobby changes
  if G.lanOverlay and G.lanTop~=name then G.lanClose();G.pending[#G.pending+1]='lan:poll=0' end
  if G.playOverlay and G.playTop~=name then G.playClose() end
  -- [stay] our own quiet question (G.lobbyTick) empties the list for a moment: the page keeps the old one that long, and is not drawn anew for the same games
  local ask=G.lanOverlay and G.lobbyAskAt and os.time()-G.lobbyAskAt<=2 and type(cfg)=='table' and type(cfg.lan_list)=='table' and cfg.lan_list
  if ask and #ask==#(G.lan.list or {}) and table.concat(ask,'\n')==table.concat(G.lan.list or {},'\n') then G.lan.gen=cfg.lan_gen end
  if type(cfg)=='table' and cfg.lan_gen and cfg.lan_gen~=G.lan.gen and not (ask and #ask<#(G.lan.list or {})) then
   G.lan.gen=cfg.lan_gen;G.lan.list=type(cfg.lan_list)=='table' and cfg.lan_list or {}
   if #G.lan.list>0 then G.lan.status=#G.lan.list..' GAME(S) FOUND.' end
   if G.lanOverlay then if G.tdHeld() then G.lanLate=true else G.lanRefresh() end end
  end
  if G.lanOverlay then local h,m=G.lanState() if (G.lanLate or h~=G.lan.isHost or m~=G.lan.members) and not G.tdHeld() then G.lanRefresh() end end
  -- the offline profile's calling card (defaultLua.lua keeps it in lab.callingCard) <-> wzm_settings.ini [game] calling_card
  do local lab=rawget(_G,'ProjectWZMLocalCustomization')
   if type(lab)=='table' and type(cfg)=='table' then
    local v=tonumber(cfg.calling_card)
    if lab.callingCard==nil and v and v>=0 then lab.callingCard=v end
    local cur=tonumber(lab.callingCard)
    if cur and cur~=G.savedCard and cur~=v then G.pending[#G.pending+1]='set:calling_card='..cur end
    G.savedCard=cur
    -- the menus show the card from the controller model social.playerCard.backgroundIndex (filled online): set it
    if cur and cur>=0 then pcall(function()
     local ds=G.cardDS or LUI.DataSourceInControllerModel.new('social.playerCard.backgroundIndex') G.cardDS=ds
     if ds:GetValue(0)~=cur then ds:SetValue(0,cur) end
    end) end
    -- the emblem, the same way ([game] emblem, model social.playerCard.emblemIndex)
    local ev=tonumber(cfg.emblem)
    if lab.emblem==nil and ev and ev>=0 then lab.emblem=ev end
    local ecur=tonumber(lab.emblem)
    if ecur and ecur~=G.savedEmblem and ecur~=ev then G.pending[#G.pending+1]='set:emblem='..ecur end
    G.savedEmblem=ecur
    if ecur and ecur>=0 then pcall(function()
     local ds=G.emblemDS or LUI.DataSourceInControllerModel.new('social.playerCard.emblemIndex') G.emblemDS=ds
     if ds:GetValue(0)~=ecur then ds:SetValue(0,ecur) end
    end) end
   end end
  -- match rules (RULES page) for the Lab's match start
  do local lab=rawget(_G,'ProjectWZMLocalCustomization') if type(lab)=='table' then local ok,t=pcall(G.rulesTable) if ok then lab.rules=t end end end
  -- bot counts from the mode card (defaultLua.lua) <-> wzm_settings.ini [game] bots_mp / bots_verdansk / bots_rebirth
  do local lab=rawget(_G,'ProjectWZMLocalCustomization')
   if type(lab)=='table' and type(cfg)=='table' then
    for _,k in ipairs({{'botsMP','lab_bots_mp'},{'botsVerdansk','lab_bots_verdansk'},{'botsRebirth','lab_bots_rebirth'}}) do
     local v=tonumber(cfg[k[2]])
     if lab[k[1]]==nil and v and v>0 then lab[k[1]]=v end
     local cur=lab[k[1]]
     if type(cur)=='number' and cur~=G['saved_'..k[2]] and cur~=v then G.pending[#G.pending+1]='set:'..k[2]..'='..cur end
     G['saved_'..k[2]]=cur
    end
    -- per-team bots and difficulty (BOTS page): 0 is a real choice here, -1 / missing = not set
    for _,k in ipairs({{'botsAllies','lab_bots_allies'},{'botsOpponents','lab_bots_opponents'},{'botDifficultyAllies','lab_bot_diff_allies'},{'botDifficultyOpponents','lab_bot_diff_opponents'},{'brDifficulty','lab_br_difficulty'},{'brResurgence','lab_br_resurgence'}}) do
     local v=tonumber(cfg[k[2]])
     if lab[k[1]]==nil and v and v>=0 then lab[k[1]]=v end
     local cur=tonumber(lab[k[1]])
     if cur and cur~=G['saved_'..k[2]] and cur~=v then G.pending[#G.pending+1]='set:'..k[2]..'='..cur end
     G['saved_'..k[2]]=cur
    end
   end end
  do local want=type(cfg)=='table' and tonumber(cfg.kbm_look_sens) or 0
     if want~=(G.lookBoost or 0) then local ok,err=pcall(G.lookSens,want) G.lookBoost=want
        G.log[#G.log+1]='log:mouse aim look sensitivity '..(want>0 and ('raised to '..want) or 'restored')..(ok and '' or (' (error '..tostring(err)..')')) end end
  -- the menu the overlay was put on has gone (closed underneath it)
  if G.overlay and G.overlayTop~=name then G.close()end
  if toggle==1 then
   if G.overlay then G.close() else G.open(top and top.menu or LUI.primaryRoot)end
  end
  local isGfx=top and top.menu and name and tostring(name):lower():find('graphic',1,true)
  if isGfx then
   local skip=type(G.cfg)~='table' or tonumber(G.cfg.skip_game_graphics)~=0
   if skip and not G.overlay and G.autoFor~=top.menu then
    G.autoFor=top.menu;G.open(top.menu);G.auto=G.overlay~=nil
    G.log[#G.log+1]='log:game graphics page skipped: advanced graphics opened'
   elseif not skip then G.addButton(top.menu) end
  else G.autoFor=nil end
  if probe==1 then
   if not G.probed and name=='MainMenuMobile' then
    G.probed=true
    local ok,res=pcall(G.probe)
    G.dump=ok and res or {'probe error: '..tostring(res)}
   end
   if top and top.menu and name and not (G.treeDone or {})[name] and (tostring(name):lower():find('setting',1,true)) then
    G.treeDone=G.treeDone or {};G.treeDone[name]=true
    local t={'TREE '..name};pcall(G.tree,top.menu,0,t)
    G.dump=G.dump or {};for _,l in ipairs(t)do G.dump[#G.dump+1]=l end
   end
  end
  -- [lastpick] the main menu starts on the choices made last; on the PC the map also decides the next start's device tier ([game] last_map)
  do local lab=rawget(_G,'ProjectWZMLocalCustomization')
   if type(lab)=='table' and type(cfg)=='table' and #(rawget(_G,'ProjectWZMMPMaps') or {})>0 then
    if G.pickLab~=lab then G.pickLab=lab local ok,err=pcall(G.pickBack,lab,cfg) if not ok then G.log[#G.log+1]='log:last choices: '..tostring(err) end end
    if not (G.lobbyLab and G.lobbyLab()) then local ok,err=pcall(G.pickKeep,lab,cfg) if not ok and not G.pickErr then G.pickErr=true G.log[#G.log+1]='log:last choices: '..tostring(err) end end
   end end
  -- [section] a new Lua state starts on the default map (or the map of the last match), which may belong to the other side: seen on
  -- the S21 FE after a lobby ended (DMZ picked, the hub showed MEAT, TEAM DEATHMATCH). Once per Lua state, not while a guest.
  do local lab=rawget(_G,'ProjectWZMLocalCustomization') local sc=G.section()
   if sc and not G.secMapOk and type(lab)=='table' and type(cfg)=='table' and #(rawget(_G,'ProjectWZMMPMaps') or {})>0 and not (G.lobbyLab and G.lobbyLab()) then
    G.secMapOk=true local m=lab.selectedMap local to
    if G.isDMZ() then to=G.dmzMap(m) and m or 'mp_mgl_escape4' elseif sc=='wz' and (not m or G.isMPMap(m)) then to=lab.lastBRMap or 'mp_mgl_escape4'   -- not m: defaultLua.lua would put MEAT there a moment later
    elseif sc=='mp' and not G.isMPMap(m) then to=lab.lastMPMap or ProjectWZMMPMaps[1].ref end
    if to and to~=m then G.setMap(lab,to) G.log[#G.log+1]='log:section: map '..tostring(m)..' -> '..to end
   end end
  -- [poinomodes] a chosen (or saved) mode the chosen map does not offer: Team Deathmatch, so the menu shows what will start
  do local lab=rawget(_G,'ProjectWZMLocalCustomization')
   if type(lab)=='table' and lab.mpMode and lab.mpMode~='war' and not (G.lobbyLab and G.lobbyLab()) then
    for _,m in ipairs(rawget(_G,'ProjectWZMMPMaps') or {}) do if m.ref==lab.selectedMap and m.nomodes and m.nomodes[lab.mpMode] then
     G.log[#G.log+1]='log:mode '..tostring(lab.mpMode)..' is not offered on '..m.ref..': Team Deathmatch' lab.mpMode='war' break end end
   end end
  -- the chosen map, for the device tier (rt.c 0x2a340a4: base detail, but the game's own tier for Verdansk)
  do local lab=rawget(_G,'ProjectWZMLocalCustomization') local m=type(lab)=='table' and lab.selectedMap
   if type(m)=='string' and m~=G.curMap then G.curMap=m;G.pending[#G.pending+1]='set:cur_map='..m end end
  -- the device tier is fixed per run (rt.c 0x2a340a4: base = the phones' map detail, but Verdansk only loads with the
  -- game's own low tier): a note on the main menu when the chosen map needs a restart
  do local lab=rawget(_G,'ProjectWZMLocalCustomization') local m=type(lab)=='table' and lab.selectedMap
   local msg=nil
   if name=='MainMenuMobile' and type(cfg)=='table' and cfg.tier_base~=nil and type(m)=='string' then
    if m=='mp_mgl_verdansk' and tonumber(cfg.tier_base)==1 then msg='RESTART THE GAME TO PLAY VERDANSK (IT USES THE LOW MAP DETAIL)'
    elseif m~='mp_mgl_verdansk' and (tonumber(cfg.tier) or -1)<1 and tonumber(cfg.device_spec)~=0 then msg='RESTART THE GAME FOR THE FULL MAP DETAIL' end
   end
   local host=top and top.menu
   if msg~=G.tierMsg or (G.tierEl and G.tierHost~=host) then
    if G.tierEl then local e=G.tierEl;G.tierEl=nil;pcall(function() e:RemoveFromParent() end) end
    G.tierMsg=msg;G.tierHost=host
    if msg and host then pcall(function() G.tierEl=colored(text(host,msg,-760,-532,1520,30,22,false),15000660) end)
     G.log[#G.log+1]='log:map detail note: '..msg end
   end end
  -- [survival] SURVIVAL mode (wzmSurvival.lua: waves, cash, HUD line) and its shop (wzmShop.lua), in a match
  do local SV=rawget(_G,'WZMSurvival')
   if type(SV)=='table' and SV.tick then
    local ok,r=pcall(SV.tick,cfg,top,name)
    if ok and type(r)=='table' then for _,l in ipairs(r) do G.pending[#G.pending+1]=l end
    elseif not ok and G.svErr~=tostring(r) then G.svErr=tostring(r);G.log[#G.log+1]='log:survival error '..tostring(r) end
    local SH=rawget(_G,'WZMShop')
    if ok and type(SH)=='table' and SH.tick and SV.active and SV.active() then
     local ok2,e2=pcall(SH.tick,LUI.primaryRoot)
     if not ok2 and G.shErr~=tostring(e2) then G.shErr=tostring(e2);G.log[#G.log+1]='log:survival shop error '..tostring(e2) end
    end
   end end
  do local ZM=rawget(_G,'WZMZombies') if type(ZM)=='table' and ZM.tick then local ok,r=pcall(ZM.tick,cfg,top,name) if ok and type(r)=='table' then for _,l in ipairs(r) do G.pending[#G.pending+1]=l end elseif not ok and G.zmErr~=tostring(r) then G.zmErr=tostring(r);G.log[#G.log+1]='log:zombies error '..tostring(r) end end end   -- [zrounds] ZOMBIE ROUNDS (wzmZombies.lua)
  G.step='ln'
  do local ok,err=pcall(G.lnTick,top,name,cfg) if not ok and G.lnErr~=tostring(err) then G.lnErr=tostring(err);G.log[#G.log+1]='log:launcher error '..tostring(err) end end
  G.step='nav'
  pcall(G.navTick,cfg)
  G.step='languard'
  pcall(G.lanGuards)
  G.step='hud'
  pcall(G.hudTick,G.cfg)
  pcall(G.guestHud)
  pcall(G.stashTick)   -- [moremodes] DMZ stash page
  do local ok,err=pcall(G.raidTick,cfg) if not ok and G.raidErr~=tostring(err) then G.raidErr=tostring(err);G.log[#G.log+1]='log:raid end error '..tostring(err) end end
  do local ok,err=pcall(G.raidClick,cfg) if not ok and G.raidCkErr~=tostring(err) then G.raidCkErr=tostring(err);G.log[#G.log+1]='log:raid end click error '..tostring(err) end end
  do local ok,err=pcall(G.exfilTick,cfg) if not ok and G.exfilErr~=tostring(err) then G.exfilErr=tostring(err);G.log[#G.log+1]='log:dmz exfil line error '..tostring(err) end end
  do local ok,err=pcall(G.voxTick) if not ok and G.voxErr~=tostring(err) then G.voxErr=tostring(err);G.log[#G.log+1]='log:bit party display error '..tostring(err) end end
  G.step='overlay'
  if G.ovTick then local ok,err=pcall(G.ovTick,cfg) if not ok and G.ovErr~=tostring(err) then G.ovErr=tostring(err);G.log[#G.log+1]='log:overlay error '..tostring(err) end end
  if G.pingTick then local ok,err=pcall(G.pingTick,cfg) if not ok and G.pingErr~=tostring(err) then G.pingErr=tostring(err);G.log[#G.log+1]='log:ping box error '..tostring(err) end end
  local out={}
  for _,l in ipairs(G.log)do out[#out+1]=l end
  for _,l in ipairs(G.pending)do out[#out+1]=l end
  if G.dump then
   local n=0
   while #G.dump>0 and n<20000 do local l=table.remove(G.dump,1);n=n+#l+6;out[#out+1]='dump:'..l end
   if #G.dump==0 then G.dump=nil end
  end
  G.log={};G.pending={}
  return table.concat(out,'\n')
 end
end
return G.tick(WZM_CFG,WZM_TOGGLE,WZM_PROBE)
