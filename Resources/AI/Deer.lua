-- Luaは行動の判断と遷移を担当し、移動・旋回・アニメーションはC++のActionで更新する。
local parameters = {
    IdleCycleCount = 2.0,
    RestDuration = 10.0,
    RecoveryDuration = 0.8,

    SearchRange = 40.0,
    LostRange = 60.0,
    SightRayHeight = 1.0,
    SightRayLength = 60.0,
    SightTargetHeight = 1.0,
    SightHorizontalFov = 90.0,
    SightVerticalFov = 60.0,
    TurnThreshold = 20.0,
    TurnAngularSpeed = 180.0,

    FreedomMinDistance = 3.0,
    FreedomMaxDistance = 10.0,
    FreedomMoveSpeed = 1.0,
    ApproachMoveSpeed = 2.0,

    AttackMoveSpeed = 8.0,
    AttackOverDistance = 20.0,
}

for name, value in pairs(parameters) do
    SetFloat(name, value)
end

local ACTION_ENTER = 1
local ACTION_UPDATE = 2
local ACTION_LATE = 3
local ACTION_EXIT = 4
local currentState = nil
local stateElapsed = 0
local restStartedAt = nil

local function ChangeState(nextState)
    if nextState == currentState then return end
    if currentState then Action(currentState, ACTION_EXIT) end

    currentState = nextState
    stateElapsed = 0
    restStartedAt = nil
    SetFloat("StateTime", 0)
    SetState(currentState)
    Action(currentState, ACTION_ENTER)
end

local function UpdateWaiting()
    if GetBool("IsTargetVisible") then
        ChangeState("Found")
        return
    end

    local duration = GetFloat("IdleCycleDuration") * GetFloat("IdleCycleCount")
    if stateElapsed >= duration then ChangeState("Rest") end
end

local function UpdateWandering()
    if GetBool("IsTargetVisible") then
        ChangeState("Found")
    elseif not GetBool("HasDestination") then
        ChangeState("Arrived")
    end
end

local function UpdateArrival()
    if GetBool("IsTargetVisible") then
        ChangeState("Found")
    elseif GetBool("AnimationFinished") then
        ChangeState("Wait")
    end
end

local function UpdateResting()
    if not GetBool("AnimationFinished") then return end
    if not restStartedAt then restStartedAt = stateElapsed end
    if GetBool("IsTargetVisible") or stateElapsed - restStartedAt >= GetFloat("RestDuration") then
        ChangeState("GetUp")
    end
end

local function UpdateGettingUp()
    if not GetBool("AnimationFinished") then return end
    ChangeState(GetBool("IsTargetVisible") and "Found" or "Wander")
end

local function UpdateFound()
    if not GetBool("IsTargetInLostRange") then
        ChangeState("Rest")
    elseif GetBool("AnimationFinished") then
        ChangeState("Approach")
    end
end

local function UpdateApproach()
    if not GetBool("IsTargetInLostRange") then
        ChangeState("Rest")
    elseif GetBool("CanCharge") and GetBool("IsFacingTarget") then
        ChangeState("Attack_Prepare")
    end
end

local function UpdateAttackPreparation()
    if GetBool("AnimationFinished") then ChangeState("Chase") end
end

local function UpdateCharging()
    if not GetBool("HasDestination") then ChangeState("Recovery") end
end

local function UpdateRecovery()
    if not GetBool("IsTargetInLostRange") then
        ChangeState("Rest")
    elseif stateElapsed >= GetFloat("RecoveryDuration") then
        ChangeState("Approach")
    end
end

local stateUpdates = {
    Wait = UpdateWaiting,
    Wander = UpdateWandering,
    Arrived = UpdateArrival,
    Rest = UpdateResting,
    GetUp = UpdateGettingUp,
    Found = UpdateFound,
    Approach = UpdateApproach,
    Attack_Prepare = UpdateAttackPreparation,
    Chase = UpdateCharging,
    Recovery = UpdateRecovery,
}

function Stop()
    if currentState then Action(currentState, ACTION_EXIT) end
    StopMovement()
    currentState = nil
    stateElapsed = 0
    SetState("Stopped")
end

function Start()
    Stop()
    ChangeState("Rest")
end

function Update(dt)
    if not currentState then Start() end
    stateElapsed = stateElapsed + dt
    SetFloat("StateTime", stateElapsed)

    Action(currentState, ACTION_UPDATE)
    stateUpdates[currentState]()
end

function LateUpdate()
    if currentState then Action(currentState, ACTION_LATE) end
end
