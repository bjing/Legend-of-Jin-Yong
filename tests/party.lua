-- 追加到 fox_walk.lua，复用菜单按键、碰撞寻路和对话。只预置队伍，不预置小村事件。
local function team(ids)
    for i=2,CC.TeamNum do JY.Base["队伍"..i]=ids[i-1] or -1 end
end
local function expectTeam(ids)
    assert(JY.Base["队伍1"]==0)
    for i=2,CC.TeamNum do
        assert(JY.Base["队伍"..i]==(ids[i-1] or -1),"wrong team slot "..i)
    end
end

local requires={[48]=47,[53]=76,[59]=58}
local excludes={[86]=87,[87]=86}
local function roundTrip(event,id)
    local others={requires[id] or (id==1 and 92 or 1)}
    for _,candidate in ipairs({2,4,9,16,17}) do
        if candidate~=id then others[#others+1]=candidate end
    end
    local function invite(answer)
        answers=answer and {answer} or {}
        local n=seen[event+1] or 0
        trigger(event+1)
        assert(seen[event+1]==n+1 and #answers==0,"wrong invitation "..id)
    end
    for pos=2,CC.TeamNum do
        local members={others[1],others[2],others[3],others[4]}
        table.insert(members,pos-1,id)
        team(members)
        leaveScene()
        local before=seen[event] or 0
        dismissMember(id)
        assert(seen[event]==before+1,"wrong dismissal "..id)
        table.remove(members,pos-1)
        expectTeam(members)
        visit(70)
        if pos==2 then
            if requires[id] or excludes[id] then
                local blocked={excludes[id] or others[2]}
                team(blocked)
                invite()
                expectTeam(blocked)
            end
            team(members)
            invite("n")
            expectTeam(members)
            team(others)
            invite("y")
            expectTeam(others)
            team(members)
        end
        invite("y")
        members[#members+1]=id
        expectTeam(members)
        for slot=0,CC.DNum-1 do
            assert(GetD(70,slot,2)~=event+1,"left behind in village "..id.." slot "..slot)
        end
    end
    log("round trip "..id.." ok")
end

local function checkDuplicates()
    for _,pair in ipairs({{30,55},{55,30}}) do
        local keep,other=pair[1],pair[2]
        team({keep,1,other,1,92})
        SetD(70,13,2,keep==30 and 147 or 119)
        SetD(70,1,2,199)
        SetD(70,59,2,171)
        JY.AfterLoadRecord()
        expectTeam({keep,1,92})
        assert(GetD(70,13,2)==0 and GetD(70,1,2)==0 and GetD(70,59,2)==171)
        instruct_10(1)
        instruct_10(other)
        expectTeam({keep,1,92})
    end
end

testParty=function()
    assert(#CC.PersonExit==#cases)
    assert(GetD(70,59,2)~=101,"invisible Hu Fei")
    for _,case in ipairs(cases) do
        log("testing "..case[2])
        roundTrip(case[1],case[2])
    end
    checkDuplicates()
end
