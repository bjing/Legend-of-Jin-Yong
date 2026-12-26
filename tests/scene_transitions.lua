-- 独立进程内开放入口、直接放置人物。这里只测切图和触发配置，剧情可达性由逐格路线验证。
local base=JY.Base
local doors,items={},{}
local exits,jumps,entrances=0,0,0
local key=-1
lib.GetKey=function() return key end
WaitKey=function() return VK_RETURN end
EventExecute=function() end  -- 不让路过剧情改变待检查的地图

local function idle(status,id)
    key=-1
    for i=1,2 do
        if status==GAME_MMAP then Game_MMap() else Game_SMap() end
        assert(JY.Status==status and JY.SubScene==id,"idle transition from "..id)
    end
end

local function place(id,x,y)
    JY.Status,JY.SubScene=GAME_SMAP,id
    base["人X1"],base["人Y1"]=x,y
    Game_SMap()
end

-- 只有使用物品才会设置 CurrentThing。以检查物品开头的脚本不能只挂在对话或路过栏。
local function requiresItem(event)
    if event<=0 then return false end
    if items[event]==nil then
        local f=assert(io.open(CONFIG.OldEventPath.."oldevent_"..event..".lua"))
        local code=f:read("a"):gsub("%-%-[^\n]*","")
        f:close()
        items[event]=code:find("^%s*if%s+instruct_4%s*%(")~=nil
    end
    return items[event]
end

for id=0,JY.SceneNum-1 do
    local scene=JY.Scene[id]
    scene["进入条件"]=0
    for n=1,2 do
        local x,y=scene["外景入口X"..n],scene["外景入口Y"..n]
        local pos=y*CC.MWidth+x
        if x>0 and doors[pos] then
            assert(doors[pos]==id,"duplicate entrance "..id)
        elseif x>0 then
            doors[pos]=id
            entrances=entrances+1
            JY.Status,JY.SubScene=GAME_MMAP,-1
            base["人X"],base["人Y"]=x-1,y
            key=VK_RIGHT
            Game_MMap()
            assert(JY.Status==GAME_SMAP and JY.SubScene==id,"entrance "..id)
            idle(GAME_SMAP,id)
            -- 从每个外景入口进入后在首个出口离开，保留游戏计算的大地图落点。
            if scene["出口X1"]>0 then
                place(id,scene["出口X1"],scene["出口Y1"])
                assert(JY.Status==GAME_MMAP,"return from "..id)
                idle(GAME_MMAP,-1)
            end
        end
    end
    for n=1,3 do
        local x,y=scene["出口X"..n],scene["出口Y"..n]
        if x>0 and y>0 then
            place(id,x,y)
            assert(JY.Status==GAME_MMAP,"exit "..id.."/"..n)
            idle(GAME_MMAP,-1)
            exits=exits+1
        end
    end
    local dest=scene["跳转场景"]
    if dest>=0 then
        place(id,scene["跳转口X1"],scene["跳转口Y1"])
        assert(JY.Status==GAME_SMAP and JY.SubScene==dest,"portal "..id)
        idle(GAME_SMAP,dest)
        jumps=jumps+1
    end
    for slot=0,CC.DNum-1 do
        local x,y=GetD(id,slot,9),GetD(id,slot,10)
        if x>=0 and x<64 and y>=0 and y<64 and GetS(id,x,y,3)==slot then
            for _,field in ipairs({2,4}) do
                local event=GetD(id,slot,field)
                -- 蜘蛛洞布景由剧情 223 清除。玄冰碧火酒的交付在客栈，由事件 366 开启。
                local decoration=id==10 and slot==0 and event==372
                assert(decoration or not requiresItem(event),
                    string.format("scene %d slot %d event %d requires item",id,slot,event))
            end
        end
    end
end
print(string.format("PASS %s: %d scenes, %d entrances, %d exits, %d portals",
    arg[2],JY.SceneNum,entrances,exits,jumps))
