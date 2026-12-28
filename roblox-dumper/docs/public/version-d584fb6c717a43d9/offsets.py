# Dumped With: roblox-dumper 3.3
# Created by: Jonah (jonahw on Discord)
# Github: https://git.jonah.cool/jonah/roblox-dumper
# Roblox Version: version-d584fb6c717a43d9
# Time Taken: 2511 ms (2.511000 seconds)
# Total Offsets: 329

class Offsets:
    ROBLOX_VERSION = "version-d584fb6c717a43d9"

    class AirProperties:
        AirDensity = 24
        GlobalWind = 60

    class Atmosphere:
        Color = 184
        Decay = 196
        Density = 208
        Glare = 212
        Haze = 216
        Offset = 220

    class BasePart:
        CastShadow = 213
        Color3 = 328
        Locked = 214
        Massless = 215
        Primitive = 296
        Reflectance = 204
        Shape = 345
        Transparency = 208

    class BloomEffect:
        Intensity = 184
        Size = 188
        Threshold = 192

    class ByteCode:
        Pointer = 16
        Size = 40

    class CachedItem:
        FileMeshData = 64

    class Camera:
        CFrame = 216
        CameraSubject = 200
        FieldOfView = 320
        Position = 252
        Rotation = 216
        ViewportInt16 = 652
        ViewportSize = 712

    class CharacterMesh:
        BaseTextureId = 200
        BodyPart = 328
        MeshId = 248
        OverlayTextureId = 296

    class ClassDescriptor:
        ClassName = 8
        Creator = 560
        EventDescriptors = 136
        FunctionDescriptors = 208
        PropertyDescriptors = 64

    class Creator:
        MapEnd = 132982528
        MapStart = 132982520

    class DataModel:
        CreatorId = 384
        GameId = 392
        GameLoaded = 1400
        JobId = 288
        PlaceId = 400
        ServerIP = 1376
        Workspace = 352

    class Descriptor:
        Name = 8

    class FakeDataModel:
        Pointer = 145086280
        RealDataModel = 464

    class FileMeshData:
        AabbMax = 700
        AabbMin = 688
        Faces = 48
        FacesEnd = 56
        Vertices = 0
        VerticesEnd = 8

    class FunctionDescriptor:
        Function = 128

    class Functions:
        Clone = 8856176
        Destroy = 8856208
        FindPartOnRay = 39200224
        FindPartOnRayWithIgnoreList = 39200352
        FindPartOnRayWithWhitelist = 39200496
        FireServer = 35173536
        Print = 9566624
        RaisePropertyChanged = 9135680
        Raycast = 39165424
        SetParent = 9137520
        SetParentInternal = 9134512
        Shapecast = 39171968

    class GuiBase2D:
        AbsolutePosition = 264
        AbsoluteRotation = 232
        AbsoluteSize = 276

    class GuiObject:
        Active = 1448
        AnchorPoint = 1368
        AutomaticSize = 1376
        BackgroundColor3 = 1344
        BackgroundTransparency = 1380
        BorderColor3 = 1356
        BorderMode = 1384
        BorderSizePixel = 1388
        ClipsDescendants = 1449
        GuiState = 1400
        Interactable = 1451
        LayoutOrder = 1408
        Position = 1296
        Rotation = 232
        Selectable = 1452
        SelectionOrder = 1436
        Size = 1328
        SizeConstraint = 1440
        Visible = 1453
        ZIndex = 1444

    class Highlight:
        Adornee = 184
        DepthMode = 224
        Enabled = 244
        FillColor = 200
        FillTransparency = 228
        OutlineColor = 212
        OutlineTransparency = 236

    class HopperBin:
        BinType = 1128

    class Humanoid:
        AutoJumpEnabled = 468
        AutoRotate = 469
        AutomaticScalingEnabled = 470
        BreakJointsOnDeath = 471
        CameraOffset = 296
        DisplayDistanceType = 384
        EvaluateStateMachine = 472
        Health = 400
        HealthDisplayDistance = 392
        HealthDisplayType = 396
        HipHeight = 404
        JumpHeight = 416
        JumpPower = 420
        MaxHealth = 424
        MaxSlopeAngle = 428
        NameDisplayDistance = 432
        NameOcclusion = 436
        RequiresNeck = 477
        RigType = 448
        SeatPart = 264
        Sit = 478
        TargetPoint = 332
        UseJumpPower = 480
        WalkSpeed = 464
        WalkSpeedCheck = 956
        WalkToPoint = 356

    class ICreator:
        Create = 0

    class InputObject:
        MousePosition = 212

    class Instance:
        ChildrenEnd = 8
        ChildrenStart = 120
        ClassDescriptor = 24
        Name = 8
        NameContainer = 112
        Parent = 104

    class Lighting:
        Ambient = 208
        Atmosphere = 472
        Brightness = 280
        ClockTime = 200
        ColorShift_Bottom = 220
        ColorShift_Top = 232
        EnvironmentDiffuseScale = 284
        EnvironmentSpecularScale = 288
        ExposureCompensation = 292
        FogColor = 244
        FogEnd = 300
        FogStart = 304
        OutdoorAmbient = 256
        ShadowSoftness = 316
        Sky = 456

    class LightingParameters:  # these are in the lighting service
        GeographicLatitude = 308
        LightColor = 348
        LightDirection = 360
        SkyAmbient = 336
        SkyAmbient2 = 312
        Source = 372
        TrueMoonPosition = 388
        TrueSunPosition = 376

    class LocalScript:
        Bytecode = 400
        Hash = 416

    class LruHolder:
        MemEnforcedLRUCache = 32

    class LruNode:
        CachedItem = 64
        MeshId = 16
        Next = 0

    class MaterialColors:
        Asphalt = 48
        Basalt = 39
        Brick = 15
        Cobblestone = 51
        Concrete = 12
        CrackedLava = 45
        Glacier = 27
        Grass = 6
        Ground = 42
        Ice = 54
        LeafyGrass = 57
        Limestone = 63
        Mud = 36
        Pavement = 66
        Rock = 24
        Salt = 60
        Sand = 18
        Sandstone = 33
        Slate = 9
        Snow = 30
        WoodPlanks = 21

    class MemEnforcedLRUCache:
        Head = 8

    class MeshContentProvider:
        LruHolder = 216

    class MeshPart:
        MeshId = 680
        TextureId = 728

    class Model:
        PrimaryPart = 600
        Scale = 324

    class ModuleScript:
        Bytecode = 312
        Hash = 328
        IsRobloxScript = 360

    class MouseService:
        InputObject = 256

    class Player:
        AccountAge = 860
        Character = 664
        DisplayName = 312
        HealthDisplayDistance = 912
        LocaleId = 1848
        NameDisplayDistance = 928
        Team = 32
        TeamColor = 940
        UserId = 768

    class Players:
        LocalPlayer = 304

    class Primitive:
        AssemblyAngularVelocity = 260
        AssemblyLinearVelocity = 248
        CFrame = 200
        Material = 582
        Orientation = 200
        Part = 528
        Position = 236
        PrimitiveFlags = 438
        Rotation = 200
        Size = 444

    class PrimitiveFlags:
        Anchored = 2
        CanCollide = 8
        CanQuery = 32
        CanTouch = 16

    class PropertyDescriptor:
        GetSetImpl = 144
        TType = 104

    class ProximityPrompt:
        ActionText = 176
        Enabled = 310
        HoldDuration = 288
        KeyboardKeyCode = 292
        MaxActivationDistance = 296
        ObjectText = 208
        RequiresLineOfSight = 311

    class RenderView:
        LightingValid = 552
        SkyboxValid = 653

    class ScriptContext:
        RequireBypass = 2112

    class Seat:
        Occupant = 432

    class Sky:
        MoonAngularSize = 580
        MoonTextureId = 200
        SkyboxBk = 248
        SkyboxDn = 296
        SkyboxFt = 344
        SkyboxLf = 392
        SkyboxOrientation = 568
        SkyboxRt = 440
        SkyboxUp = 488
        StarCount = 584
        SunAngularSize = 588
        SunTextureId = 536

    class SpecialMesh:
        MeshId = 248
        Offset = 184
        Scale = 196
        TextureId = 296

    class TaskScheduler:
        JobEnd = 208
        JobName = 24
        JobStart = 200
        MaxFps = 176
        Pointer = 142190312

    class Team:
        TeamColor = 184

    class Terrain:
        GrassLength = 392
        MaterialColors = 1072
        WaterColor = 376
        WaterReflectance = 400
        WaterTransparency = 404
        WaterWaveSize = 408
        WaterWaveSpeed = 412

    class TextButton:
        AutoButtonColor = 2500
        ContentText = 3576
        Font = 4408
        LineHeight = 3856
        LocalizedText = 3576
        MaxVisibleGraphemes = 4420
        Modal = 2501
        RichText = 4110
        Selected = 2502
        Text = 3576
        TextColor3 = 4384
        TextDirection = 4016
        TextScaled = 4102
        TextSize = 4428
        TextStrokeColor3 = 4396
        TextStrokeTransparency = 4432
        TextTransparency = 4436
        TextTruncate = 4440
        TextWrapped = 4104
        TextXAlignment = 4444
        TextYAlignment = 3928

    class TextLabel:
        ContentText = 2936
        Font = 3768
        LineHeight = 3216
        LocalizedText = 2936
        MaxVisibleGraphemes = 3780
        RichText = 3470
        Text = 2936
        TextColor3 = 3744
        TextDirection = 3376
        TextScaled = 3462
        TextSize = 3788
        TextStrokeColor3 = 3756
        TextStrokeTransparency = 3792
        TextTransparency = 3796
        TextTruncate = 3800
        TextWrapped = 3464
        TextXAlignment = 3804
        TextYAlignment = 3288

    class Tool:
        CanBeDropped = 1208
        Enabled = 1209
        Grip = 1160
        GripForward = 1184
        GripPos = 1196
        GripRight = 1160
        GripUp = 1172
        ManualActivationOnly = 1210
        RequiresHandle = 1211
        Tooltip = 1128

    class Types:
        AllTypes = 141104184

    class Value:
        Value = 184

    class VehicleSeat:
        MaxSpeed = 456
        Occupant = 424
        SteerFloat = 464
        ThrottleFloat = 472
        Torque = 476
        TurnSpeed = 480

    class VisualEngine:
        Dimensions = 2784
        FakeDataModel = 2752
        Pointer = 135385248
        RenderView = 3056
        ViewMatrix = 384

    class Workspace:
        CurrentCamera = 1176
        ReadOnlyGravity = 2488
        World = 1008

    class World:
        AirProperties = 544
        Gravity = 528
        Primitives = 656
        WorldSteps = 1800


    class ReflectionType:
        Void = 0
        Bool = 1
        Int = 2
        Int64 = 3
        Float = 4
        Double = 5
        String = 6
        ProtectedString = 7
        Instance = 8
        Instances = 9
        Ray = 10
        Vector2 = 11
        Vector3 = 12
        Vector2Int16 = 13
        Vector3Int16 = 14
        Rect2d = 15
        CoordinateFrame = 16
        Color3 = 17
        Color3uint8 = 18
        UDim = 19
        UDim2 = 20
        Faces = 21
        Axes = 22
        Region3 = 23
        Region3Int16 = 24
        CellId = 25
        GuidData = 26
        PhysicalProperties = 27
        BrickColor = 28
        SystemAddress = 29
        BinaryString = 30
        Surface = 31
        Enum = 32
        Property = 33
        Tuple = 34
        ValueArray = 35
        ValueTable = 36
        ValueMap = 37
        Variant = 38
        GenericFunction = 39
        WeakFunctionRef = 40
        ColorSequence = 41
        ColorSequenceKeypoint = 42
        NumberRange = 43
        NumberSequence = 44
        NumberSequenceKeypoint = 45
        InputObject = 46
        Connection = 47
        ContentId = 48
        DescribedBase = 49
        RefType = 50
        QFont = 51
        QDir = 52
        EventInstance = 53
        TweenInfo = 54
        DockWidgetPluginGuiInfo = 55
        PluginDrag = 56
        Random = 57
        PathWaypoint = 58
        FloatCurveKey = 59
        RotationCurveKey = 60
        SharedString = 61
        DateTime = 62
        RaycastParams = 63
        RaycastResult = 64
        OverlapParams = 65
        LazyTable = 66
        DebugTable = 67
        CatalogSearchParams = 68
        OptionalCoordinateFrame = 69
        CSGPropertyData = 70
        UniqueId = 71
        Font = 72
        Blackboard = 73
        Max = 74

