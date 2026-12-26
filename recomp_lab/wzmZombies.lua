-- wzmZombies.lua - [zrounds] ZOMBIE ROUNDS: classic round-based zombies in an arena on Rebirth Island.
-- Global WZMZombies. Android: appended to wzmGraphics.lua in the bundle (tools/android/make_android.py); PC: loaded into
-- every new Lua state by runtime/lab_offline.c like wzmSurvival.lua. Ticked from ProjectWZMGfx.tick ([zrounds] line in
-- wzmGraphics.lua) about 5 times a second.
-- The match is Resurgence on Rebirth (the BR mode entry id 23 in defaultLua.lua). The native half (tools/android/zrounds.c,
-- runtime/lab_offline.c [zrounds]) makes every bot a zombie once it has landed (only punches: its commands ask for fists,
-- no weapon pickup; no Zombie Royale abilities, Luka 2026-12-17), holds them under the map and releases them; this file
-- runs the rounds:
--   prep: the player lands and loots while the bots are turned into zombies; the arena (a circle of ARENA_R units, an
--     invisible wall) forms where the player first stands; then FIRST_REST seconds
--   round n (played like classic round-based zombies): QUOTA(n) zombies must go down, at most CAP(n) of them out at once,
--     coming in from the arena's edges; they get tougher (MUL_Z) and hit harder (MUL_PL) every round; then INTERMISSION
--     seconds of rest. Points: 10 a hit, 60 a kill (native side). Armor plates are the game's own (Battle Royale).
--   a hit that would kill the player costs one of LIVES; with none left the run is over: GAME OVER, the match is left
-- In the menu: Rebirth (BR page, ZOMBIE ROUNDS) and the MP maps' mode list (since 2026-12-22, beta; before: dev only).
local _zr_init = (function()
local Z=rawget(_G,'WZMZombies')
if type(Z)~='table' then Z={} rawset(_G,'WZMZombies',Z) end
Z.v=2
Z.MODE_ID=23
-- tuning ---------------------------------------------------------------------------------------------------------------
Z.LIVES=Z.LIVES or 3
Z.FIRST_REST=Z.FIRST_REST or 25      -- seconds from "zombies ready and the player on the ground" to round 1
Z.INTERMISSION=Z.INTERMISSION or 10
Z.MP_SPAWN_R=Z.MP_SPAWN_R or 5000  -- MP maps: zombies come in at path nodes this far from where the player first stood (no wall)
Z.ARENA_R=Z.ARENA_R or 2200          -- arena radius in game units (about 56 m); 0 = the whole island
Z.GAMEOVER_LEAVE=Z.GAMEOVER_LEAVE or 15
Z.EMPTY_END=Z.EMPTY_END or 5         -- safety net: nobody out and nobody left to come for this many seconds = the round is over
Z.PREP_MAX=Z.PREP_MAX or 150         -- round 1 starts after this many seconds in any case
-- classic pacing: 6, 8, 13, 18, 24 zombies in rounds 1-5, then quadratic growth
local Q={6,8,13,18,24}
function Z.QUOTA(n) if Q[n] then return Q[n] end return math.min(150,math.floor(24+0.6*(n-5)*(n-5)+4*(n-5))) end
function Z.CAP(n,avail) return math.max(1,math.min(avail>0 and avail or 3,2+n)) end   -- out at once
-- toughness like the classic health curve: +35% a round up to round 9, then x1.1 a round
function Z.TOUGH(n) if n<10 then return 1+0.35*(n-1) end local t=1+0.35*8 for _=10,n do t=t*1.1 end return t end
function Z.MUL_Z(n) return math.max(3,math.floor(100/Z.TOUGH(n))) end   -- percent of the player's damage to zombies
function Z.MUL_PL(n) return math.min(250,35+10*n) end                -- percent of the zombies' punches to the player (round 1: 45%, about 5 punches from full health)
-- state ----------------------------------------------------------------------------------------------------------------
local st=Z._st or {}
Z._st=st
local function out(l) st.out=st.out or {} st.out[#st.out+1]=l end
local function log(l) out('log:zombies: '..l) end
local function now() local ok,t=pcall(os.time) return ok and t or 0 end
local function inGame() local ig=false pcall(function() ig=CONDITIONS.InGame() and true or false end) return ig end
local function flush() local r=st.out or {} st.out={} return r end
local function num(t,k) return type(t)=='table' and tonumber(t[k]) or 0 end
function Z.active() return st.on==true end
function Z.state() return {round=st.round or 0,phase=st.phase or 'off',left=math.max(0,st.left or 0),lives=st.lives or 0,kills=st.kills or 0,points=st.points or 0,arena=st.arena or 0} end
-- the front end: is ZOMBIE ROUNDS picked?
local function onMP()   -- the picked map is a multiplayer map (the in-game Lua state is new: worked out again there)
 local lab=rawget(_G,'ProjectWZMLocalCustomization') if type(lab)~='table' then return false end
 for _,m in ipairs(rawget(_G,'ProjectWZMMPMaps') or {}) do if m.ref==lab.selectedMap then return true end end
 return false
end
-- a guest in somebody's lobby, by what the native side keeps: while a match loads there is a new Lua state, with neither
-- G.lan.joined nor G.lobbyNow. An active lobby party decides (ours or not, as in dmz_guest.inc); the note (lan:lobby_mem)
-- only counts without one: right after joining it can still be empty, and an old one can still say guest.
local function keptGuest(cfg)
 if type(cfg)~='table' then return false end
 if tonumber(cfg.lobby_act)==1 then return tonumber(cfg.lobby_host)==0 end
 return tostring(cfg.lobby_mem or ''):sub(1,6)=='guest|'
end
local function picked(cfg)
 local lab=rawget(_G,'ProjectWZMLocalCustomization')
 if type(lab)~='table' then return false end
 local mp=false for _,m in ipairs(rawget(_G,'ProjectWZMMPMaps') or {}) do if m.ref==lab.selectedMap then mp=true end end
 if mp then if lab.mpMode~='zrounds' then return false end   -- MP maps: the whole map is the arena, no plane, armor plates from the match rules
 elseif lab.selectedMap~='mp_mgl_escape4' or tonumber(lab.brResurgence)~=Z.MODE_ID then return false end
 st.mp=mp
 if keptGuest(cfg) then return false end
 local G=rawget(_G,'ProjectWZMGfx') if type(G)=='table' and ((type(G.lan)=='table' and G.lan.joined) or (type(G.lobbyNow)=='table' and G.lobbyNow.role=='guest')) then return false end   -- a LAN guest is not the server (lan.joined is lost with every new Lua state, so after a match; lobbyNow is read from the member list)
 return true
end
-- HUD ------------------------------------------------------------------------------------------------------------------
local RED,WHT=13382451,16777215
local function mkText(parent,x,y,w,h,size)
 local e=LUI.UIText.new();e:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,x*_1080p,(x+w)*_1080p,y*_1080p,(y+h)*_1080p)
 e:SetFont(FONTS.GetFont(FONTS.PrimaryBold.File));e:SetFontSize(size*_1080p);e:SetAlignment(LUI.Alignment.Center)
 parent:addElement(e);return e
end
local function hudOff() if st.hud then local h=st.hud st.hud=nil pcall(function() h:RemoveFromParent() end) end end
local function banner(t,sub,secs) st.banner=t st.bannerSub=sub st.bannerUntil=now()+(secs or 4) end
local function hud(root,menuUp)
 if not root then return end
 if st.hudRoot~=root or not st.hud then
  hudOff()
  local o=LUI.UIElement.new();o.id='WZMZombiesHud';o:SetAnchorsAndPosition(0,0,0,0,0,0,0,0)
  pcall(function() o:SetHandleMouse(false) end)
  local bg=LUI.UIImage.new();bg:SetAnchorsAndPosition(0.5,0.5,0.5,0.5,-430*_1080p,430*_1080p,-536*_1080p,-490*_1080p);bg:SetRGBFromInt(0);bg:SetAlpha(0.55);o:addElement(bg)
  st.hudLine=mkText(o,-420,-530,840,34,28)
  st.hudBanner=mkText(o,-800,-300,1600,80,70);st.hudBanner:SetRGBFromInt(RED)
  st.hudSub=mkText(o,-800,-215,1600,40,30)
  root:addElement(o);st.hud=o;st.hudRoot=root;st.hudCache={}
 end
 local c=st.hudCache
 local line
 local pts=st.points or 0
 if st.phase=='round' then line=string.format('ROUND %d   |   ZOMBIES LEFT %d   |   POINTS %d   |   LIVES %d',st.round,math.max(0,st.left or 0),pts,st.lives or 0)
 elseif st.phase=='rest' then line=string.format('ROUND %d IN %d   |   POINTS %d   |   LIVES %d',st.round+1,math.max(0,math.ceil((st.restUntil or now())-now())),pts,st.lives or 0)
 elseif st.phase=='prep' then
  if st.restUntil then line=string.format('ROUND 1 IN %d   |   LIVES %d',math.max(0,math.ceil(st.restUntil-now())),st.lives or 0)
  elseif not st.mp and Z.ARENA_R>0 and (st.arena or 0)~=1 then line='LAND WHERE YOU WANT TO HOLD OUT: THAT IS YOUR ARENA'
  else line=string.format('THE DEAD ARE RISING  (%d)   |   LOOT UP',st.ready or 0) end
 else line=string.format('GAME OVER   |   ROUND %d   |   %d KILLS',st.round or 0,st.kills or 0) end
 if c.line~=line then c.line=line st.hudLine:setText(line) end
 local b,sub='',''
 if st.banner and now()<(st.bannerUntil or 0) then b=st.banner sub=st.bannerSub or '' end
 if st.phase=='over' then b='GAME OVER' sub=string.format('YOU SURVIVED %d ROUND%s  -  %d ZOMBIES DOWN  -  %d POINTS',math.max(0,(st.round or 1)-1),(st.round or 1)-1==1 and '' or 'S',st.kills or 0,st.points or 0) end
 if c.b~=b then c.b=b st.hudBanner:setText(b) end
 if c.sub~=sub then c.sub=sub st.hudSub:setText(sub) end
 local a=menuUp and 0 or 1
 if c.a~=a then c.a=a st.hud:SetAlpha(a) end
end
-- rounds ---------------------------------------------------------------------------------------------------------------
local function avail(zr) return num(zr,'zomb') end
local function startRound(zr)
 st.round=(st.round or 0)+1 st.phase='round' st.roundAt=now() st.emptyAt=nil st.k0=num(zr,'k') st.left=Z.QUOTA(st.round)
 local cap=Z.CAP(st.round,avail(zr))
 out('zr:mulz='..Z.MUL_Z(st.round)) out('zr:mulpl='..Z.MUL_PL(st.round)) out('zr:cap='..cap) out('zr:budget='..Z.QUOTA(st.round)) out('zr:phase=0')
 banner('ROUND '..st.round,Z.QUOTA(st.round)..' ZOMBIES',4)
 log(string.format('round %d: %d zombies, %d at once, player damage to zombies %d%%, zombie damage %d%% (%d zombies ready, %d points)',st.round,Z.QUOTA(st.round),cap,Z.MUL_Z(st.round),Z.MUL_PL(st.round),avail(zr),st.points or 0))
end
local function endRound()
 st.phase='rest' st.restUntil=now()+Z.INTERMISSION out('zr:phase=1') out('zr:budget=0')
 banner('ROUND '..st.round..' SURVIVED','NEXT ROUND IN '..Z.INTERMISSION..' SECONDS',5) log('round '..st.round..' cleared')
end
local function gameOver()
 st.phase='over' st.overAt=now() out('zr:phase=1') out('zr:budget=0') out('zr:infect=0')
 log(string.format('game over in round %d, %d zombies down',st.round or 0,st.kills or 0))
end
local function leave()
 pcall(function()
  for k,v in pairs(Engine) do if tostring(k):find('f0a98e9884853762',1,true) then v(true,'StopServerAndLeave') return end end
 end)
end
-- Rebirth: the game's bot script (2e6a95dfe7dfc5f8.gsc) puts a bot to sleep that is more than 5900 units away from every
-- player (flat or in height) for 30 seconds, and later takes it out of the match. The zombies resting under the map are that
-- far away: 14 at the start, 6 after 7 minutes (Retroid, 2026-12-22). In this mode every bot counts as near. The script's
-- dvars do not exist offline and Lua cannot create one, so the native side does it (Android: zrCmd "far"; PC: main.c).
local function keepBots(on)
 if st.keep==on then return end st.keep=on
 out('zr:far='..(on and 1 or 0))
end
local function matchTick(zr)
 -- zr:reset=1 only works with the next server frame; until then zr still holds the match before (dead=1, its kills): a second
 -- match in the same session was over at once ("game over in round 0", 2026-12-22)
 if not st.fresh then if num(zr,'dead')==1 or num(zr,'k')>0 then return end st.fresh=true end
 st.kills=num(zr,'k') st.points=num(zr,'pts')
 local ar=num(zr,'arena') if ar==1 and st.arena~=1 and not st.mp then banner('THIS IS YOUR ARENA','STAY INSIDE - THE DEAD COME FROM THE EDGES',5) log('arena set') end st.arena=ar
 local lv=num(zr,'lives')
 if st.lives and lv<st.lives and st.phase~='over' then banner('YOU WENT DOWN',lv==0 and 'LAST LIFE - DO NOT GO DOWN AGAIN' or (lv..' LIVES LEFT'),3) log('player went down, lives left '..lv) end
 st.lives=lv
 if st.phase~='over' and num(zr,'dead')==1 then gameOver() end
 if st.phase=='prep' then
  st.ready=avail(zr)
  local onGround=num(zr,'hum')>0 and (st.mp or Z.ARENA_R<=0 or st.arena==1)
  if not st.restUntil and ((onGround and st.ready>=math.min(3,math.max(1,num(zr,'bots')-num(zr,'res')))) or now()-(st.onAt or now())>Z.PREP_MAX) then
   st.restUntil=now()+Z.FIRST_REST banner('ZOMBIES INCOMING','ROUND 1 IN '..Z.FIRST_REST..' SECONDS',4)
   log(string.format('prep: %d zombies ready, %d bots still human, %d waiting, %d reserve',st.ready,num(zr,'inf'),num(zr,'wait'),num(zr,'res')))
  end
  if st.restUntil and now()>=st.restUntil then startRound(zr) end
 elseif st.phase=='round' then
  st.left=Z.QUOTA(st.round)-(num(zr,'k')-(st.k0 or 0))
  -- more zombies may have risen since the round started: let more out at once
  local cap=Z.CAP(st.round,avail(zr)) if cap~=st.capSent then st.capSent=cap out('zr:cap='..cap) end
  -- a round must never hang on a zombie that went missing in the count: none out, none left to come, but some still "left"
  -- (not in the first seconds: zr still shows the budget from before the round)
  if st.left>0 and num(zr,'phase')==0 and num(zr,'bud')<=0 and num(zr,'act')<=0 and now()-(st.roundAt or now())>=Z.EMPTY_END then st.emptyAt=st.emptyAt or now() else st.emptyAt=nil end
  if st.left<=0 then endRound()
  elseif st.emptyAt and now()-st.emptyAt>=Z.EMPTY_END then log(string.format('round %d: %d zombies missing in the count, nobody left to come: ended',st.round,st.left)) endRound() end
 elseif st.phase=='rest' then
  if now()>=(st.restUntil or 0) then startRound(zr) end
 elseif st.phase=='over' then
  if Z.GAMEOVER_LEAVE>0 and now()-(st.overAt or now())>=Z.GAMEOVER_LEAVE and not st.left_sent then st.left_sent=true log('leaving the match') leave() end
 end
end
function Z.tick(cfg,top,name)
 st.out=st.out or {}
 local zr=type(cfg)=='table' and cfg.zr or nil
 if not inGame() then
  if st.on then st.on=false hudOff() log('match left') end
  local want=picked(cfg) and 1 or 0
  keepBots(want==1 and not onMP())
  if (want==1 or num(zr,'armed')==1) and num(zr,'armed')~=want and (st.armAt==nil or now()-st.armAt>2) then st.armAt=now() if want==1 then out('zr:mp='..(onMP() and 1 or 0)) end out('zr:armed='..want) end
  if want==1 and num(zr,'mp')~=(onMP() and 1 or 0) and (st.mpAt==nil or now()-st.mpAt>2) then st.mpAt=now() out('zr:mp='..(onMP() and 1 or 0)) end
  if num(zr,'on')==1 and (st.offAt==nil or now()-st.offAt>2) then st.offAt=now() out('zr:on=0') end
  return flush()
 end
 keepBots(num(zr,'armed')==1 and not (onMP() or num(zr,'mp')==1))
 if num(zr,'armed')~=1 then return flush() end
 if not st.on then
  st.mp=onMP() or num(zr,'mp')==1 st.on=true st.round=0 st.phase='prep' st.restUntil=nil st.onAt=now() st.lives=Z.LIVES st.kills=0 st.points=0 st.arena=0 st.k0=0 st.left=0 st.overAt=nil st.left_sent=nil st.capSent=nil st.banner=nil st.fresh=nil
  out('zr:reset=1') out('zr:lives='..Z.LIVES) out('zr:phase=1') out('zr:budget=0') out('zr:cap=0') out('zr:arena='..(st.mp and Z.MP_SPAWN_R or Z.ARENA_R)) out('zr:infect=0') out('zr:show='..(rawget(_G,'ProjectWZMZombieShow') and 1 or 0)) out('zr:on=1')
  banner('ZOMBIE ROUNDS',st.mp and 'THE DEAD ARE COMING - HOLD OUT AS LONG AS YOU CAN' or 'WHERE YOU LAND IS YOUR ARENA - LOOT UP AND HOLD OUT',6)
  log('zombie rounds match started')
  return flush()
 end
 local ok,err=pcall(matchTick,zr)
 if not ok and st.lastErr~=tostring(err) then st.lastErr=tostring(err) log('error '..tostring(err)) end
 local ok2,err2=pcall(hud,LUI.primaryRoot,name~=nil)
 if not ok2 and st.lastHudErr~=tostring(err2) then st.lastHudErr=tostring(err2) log('hud error '..tostring(err2)) end
 return flush()
end
end)()
