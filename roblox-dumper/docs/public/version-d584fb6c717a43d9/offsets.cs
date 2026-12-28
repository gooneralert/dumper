/*
 * Dumped With: roblox-dumper 3.3
 * Created by: Jonah (jonahw on Discord)
 * Github: https://git.jonah.cool/jonah/roblox-dumper
 * Roblox Version: version-d584fb6c717a43d9
 * Time Taken: 2511 ms (2.511000 seconds)
 * Total Offsets: 329
 */

using System;

namespace RobloxOffsets
{
    public static class Metadata
    {
        public const string RobloxVersion = "version-d584fb6c717a43d9";
    }

    public static class AirProperties
    {
        public const ulong AirDensity = 0x18;
        public const ulong GlobalWind = 0x3C;
    }

    public static class Atmosphere
    {
        public const ulong Color = 0xB8;
        public const ulong Decay = 0xC4;
        public const ulong Density = 0xD0;
        public const ulong Glare = 0xD4;
        public const ulong Haze = 0xD8;
        public const ulong Offset = 0xDC;
    }

    public static class BasePart
    {
        public const ulong CastShadow = 0xD5;
        public const ulong Color3 = 0x148;
        public const ulong Locked = 0xD6;
        public const ulong Massless = 0xD7;
        public const ulong Primitive = 0x128;
        public const ulong Reflectance = 0xCC;
        public const ulong Shape = 0x159;
        public const ulong Transparency = 0xD0;
    }

    public static class BloomEffect
    {
        public const ulong Intensity = 0xB8;
        public const ulong Size = 0xBC;
        public const ulong Threshold = 0xC0;
    }

    public static class ByteCode
    {
        public const ulong Pointer = 0x10;
        public const ulong Size = 0x28;
    }

    public static class CachedItem
    {
        public const ulong FileMeshData = 0x40;
    }

    public static class Camera
    {
        public const ulong CFrame = 0xD8;
        public const ulong CameraSubject = 0xC8;
        public const ulong FieldOfView = 0x140;
        public const ulong Position = 0xFC;
        public const ulong Rotation = 0xD8;
        public const ulong ViewportInt16 = 0x28C;
        public const ulong ViewportSize = 0x2C8;
    }

    public static class CharacterMesh
    {
        public const ulong BaseTextureId = 0xC8;
        public const ulong BodyPart = 0x148;
        public const ulong MeshId = 0xF8;
        public const ulong OverlayTextureId = 0x128;
    }

    public static class ClassDescriptor
    {
        public const ulong ClassName = 0x8;
        public const ulong Creator = 0x230;
        public const ulong EventDescriptors = 0x88;
        public const ulong FunctionDescriptors = 0xD0;
        public const ulong PropertyDescriptors = 0x40;
    }

    public static class Creator
    {
        public const ulong MapEnd = 0x7ED2700;
        public const ulong MapStart = 0x7ED26F8;
    }

    public static class DataModel
    {
        public const ulong CreatorId = 0x180;
        public const ulong GameId = 0x188;
        public const ulong GameLoaded = 0x578;
        public const ulong JobId = 0x120;
        public const ulong PlaceId = 0x190;
        public const ulong ServerIP = 0x560;
        public const ulong Workspace = 0x160;
    }

    public static class Descriptor
    {
        public const ulong Name = 0x8;
    }

    public static class FakeDataModel
    {
        public const ulong Pointer = 0x8A5D748;
        public const ulong RealDataModel = 0x1D0;
    }

    public static class FileMeshData
    {
        public const ulong AabbMax = 0x2BC;
        public const ulong AabbMin = 0x2B0;
        public const ulong Faces = 0x30;
        public const ulong FacesEnd = 0x38;
        public const ulong Vertices = 0x0;
        public const ulong VerticesEnd = 0x8;
    }

    public static class FunctionDescriptor
    {
        public const ulong Function = 0x80;
    }

    public static class Functions
    {
        public const ulong Clone = 0x872270;
        public const ulong Destroy = 0x872290;
        public const ulong FindPartOnRay = 0x25625E0;
        public const ulong FindPartOnRayWithIgnoreList = 0x2562660;
        public const ulong FindPartOnRayWithWhitelist = 0x25626F0;
        public const ulong FireServer = 0x218B4A0;
        public const ulong Print = 0x91F9A0;
        public const ulong RaisePropertyChanged = 0x8B6640;
        public const ulong Raycast = 0x2559DF0;
        public const ulong SetParent = 0x8B6D70;
        public const ulong SetParentInternal = 0x8B61B0;
        public const ulong Shapecast = 0x255B780;
    }

    public static class GuiBase2D
    {
        public const ulong AbsolutePosition = 0x108;
        public const ulong AbsoluteRotation = 0xE8;
        public const ulong AbsoluteSize = 0x114;
    }

    public static class GuiObject
    {
        public const ulong Active = 0x5A8;
        public const ulong AnchorPoint = 0x558;
        public const ulong AutomaticSize = 0x560;
        public const ulong BackgroundColor3 = 0x540;
        public const ulong BackgroundTransparency = 0x564;
        public const ulong BorderColor3 = 0x54C;
        public const ulong BorderMode = 0x568;
        public const ulong BorderSizePixel = 0x56C;
        public const ulong ClipsDescendants = 0x5A9;
        public const ulong GuiState = 0x578;
        public const ulong Interactable = 0x5AB;
        public const ulong LayoutOrder = 0x580;
        public const ulong Position = 0x510;
        public const ulong Rotation = 0xE8;
        public const ulong Selectable = 0x5AC;
        public const ulong SelectionOrder = 0x59C;
        public const ulong Size = 0x530;
        public const ulong SizeConstraint = 0x5A0;
        public const ulong Visible = 0x5AD;
        public const ulong ZIndex = 0x5A4;
    }

    public static class Highlight
    {
        public const ulong Adornee = 0xB8;
        public const ulong DepthMode = 0xE0;
        public const ulong Enabled = 0xF4;
        public const ulong FillColor = 0xC8;
        public const ulong FillTransparency = 0xE4;
        public const ulong OutlineColor = 0xD4;
        public const ulong OutlineTransparency = 0xEC;
    }

    public static class HopperBin
    {
        public const ulong BinType = 0x468;
    }

    public static class Humanoid
    {
        public const ulong AutoJumpEnabled = 0x1D4;
        public const ulong AutoRotate = 0x1D5;
        public const ulong AutomaticScalingEnabled = 0x1D6;
        public const ulong BreakJointsOnDeath = 0x1D7;
        public const ulong CameraOffset = 0x128;
        public const ulong DisplayDistanceType = 0x180;
        public const ulong EvaluateStateMachine = 0x1D8;
        public const ulong Health = 0x190;
        public const ulong HealthDisplayDistance = 0x188;
        public const ulong HealthDisplayType = 0x18C;
        public const ulong HipHeight = 0x194;
        public const ulong JumpHeight = 0x1A0;
        public const ulong JumpPower = 0x1A4;
        public const ulong MaxHealth = 0x1A8;
        public const ulong MaxSlopeAngle = 0x1AC;
        public const ulong NameDisplayDistance = 0x1B0;
        public const ulong NameOcclusion = 0x1B4;
        public const ulong RequiresNeck = 0x1DD;
        public const ulong RigType = 0x1C0;
        public const ulong SeatPart = 0x108;
        public const ulong Sit = 0x1DE;
        public const ulong TargetPoint = 0x14C;
        public const ulong UseJumpPower = 0x1E0;
        public const ulong WalkSpeed = 0x1D0;
        public const ulong WalkSpeedCheck = 0x3BC;
        public const ulong WalkToPoint = 0x164;
    }

    public static class ICreator
    {
        public const ulong Create = 0x0;
    }

    public static class InputObject
    {
        public const ulong MousePosition = 0xD4;
    }

    public static class Instance
    {
        public const ulong ChildrenEnd = 0x8;
        public const ulong ChildrenStart = 0x78;
        public const ulong ClassDescriptor = 0x18;
        public const ulong Name = 0x8;
        public const ulong NameContainer = 0x70;
        public const ulong Parent = 0x68;
    }

    public static class Lighting
    {
        public const ulong Ambient = 0xD0;
        public const ulong Atmosphere = 0x1D8;
        public const ulong Brightness = 0x118;
        public const ulong ClockTime = 0xC8;
        public const ulong ColorShift_Bottom = 0xDC;
        public const ulong ColorShift_Top = 0xE8;
        public const ulong EnvironmentDiffuseScale = 0x11C;
        public const ulong EnvironmentSpecularScale = 0x120;
        public const ulong ExposureCompensation = 0x124;
        public const ulong FogColor = 0xF4;
        public const ulong FogEnd = 0x12C;
        public const ulong FogStart = 0x130;
        public const ulong OutdoorAmbient = 0x100;
        public const ulong ShadowSoftness = 0x13C;
        public const ulong Sky = 0x1C8;
    }

    // these are in the lighting service
    public static class LightingParameters
    {
        public const ulong GeographicLatitude = 0x134;
        public const ulong LightColor = 0x15C;
        public const ulong LightDirection = 0x168;
        public const ulong SkyAmbient = 0x150;
        public const ulong SkyAmbient2 = 0x138;
        public const ulong Source = 0x174;
        public const ulong TrueMoonPosition = 0x184;
        public const ulong TrueSunPosition = 0x178;
    }

    public static class LocalScript
    {
        public const ulong Bytecode = 0x190;
        public const ulong Hash = 0x1A0;
    }

    public static class LruHolder
    {
        public const ulong MemEnforcedLRUCache = 0x20;
    }

    public static class LruNode
    {
        public const ulong CachedItem = 0x40;
        public const ulong MeshId = 0x10;
        public const ulong Next = 0x0;
    }

    public static class MaterialColors
    {
        public const ulong Asphalt = 0x30;
        public const ulong Basalt = 0x27;
        public const ulong Brick = 0xF;
        public const ulong Cobblestone = 0x33;
        public const ulong Concrete = 0xC;
        public const ulong CrackedLava = 0x2D;
        public const ulong Glacier = 0x1B;
        public const ulong Grass = 0x6;
        public const ulong Ground = 0x2A;
        public const ulong Ice = 0x36;
        public const ulong LeafyGrass = 0x39;
        public const ulong Limestone = 0x3F;
        public const ulong Mud = 0x24;
        public const ulong Pavement = 0x42;
        public const ulong Rock = 0x18;
        public const ulong Salt = 0x3C;
        public const ulong Sand = 0x12;
        public const ulong Sandstone = 0x21;
        public const ulong Slate = 0x9;
        public const ulong Snow = 0x1E;
        public const ulong WoodPlanks = 0x15;
    }

    public static class MemEnforcedLRUCache
    {
        public const ulong Head = 0x8;
    }

    public static class MeshContentProvider
    {
        public const ulong LruHolder = 0xD8;
    }

    public static class MeshPart
    {
        public const ulong MeshId = 0x2A8;
        public const ulong TextureId = 0x2D8;
    }

    public static class Model
    {
        public const ulong PrimaryPart = 0x258;
        public const ulong Scale = 0x144;
    }

    public static class ModuleScript
    {
        public const ulong Bytecode = 0x138;
        public const ulong Hash = 0x148;
        public const ulong IsRobloxScript = 0x168;
    }

    public static class MouseService
    {
        public const ulong InputObject = 0x100;
    }

    public static class Player
    {
        public const ulong AccountAge = 0x35C;
        public const ulong Character = 0x298;
        public const ulong DisplayName = 0x138;
        public const ulong HealthDisplayDistance = 0x390;
        public const ulong LocaleId = 0x738;
        public const ulong NameDisplayDistance = 0x3A0;
        public const ulong Team = 0x20;
        public const ulong TeamColor = 0x3AC;
        public const ulong UserId = 0x300;
    }

    public static class Players
    {
        public const ulong LocalPlayer = 0x130;
    }

    public static class Primitive
    {
        public const ulong AssemblyAngularVelocity = 0x104;
        public const ulong AssemblyLinearVelocity = 0xF8;
        public const ulong CFrame = 0xC8;
        public const ulong Material = 0x246;
        public const ulong Orientation = 0xC8;
        public const ulong Part = 0x210;
        public const ulong Position = 0xEC;
        public const ulong PrimitiveFlags = 0x1B6;
        public const ulong Rotation = 0xC8;
        public const ulong Size = 0x1BC;
    }

    public static class PrimitiveFlags
    {
        public const ulong Anchored = 0x2;
        public const ulong CanCollide = 0x8;
        public const ulong CanQuery = 0x20;
        public const ulong CanTouch = 0x10;
    }

    public static class PropertyDescriptor
    {
        public const ulong GetSetImpl = 0x90;
        public const ulong TType = 0x68;
    }

    public static class ProximityPrompt
    {
        public const ulong ActionText = 0xB0;
        public const ulong Enabled = 0x136;
        public const ulong HoldDuration = 0x120;
        public const ulong KeyboardKeyCode = 0x124;
        public const ulong MaxActivationDistance = 0x128;
        public const ulong ObjectText = 0xD0;
        public const ulong RequiresLineOfSight = 0x137;
    }

    public static class RenderView
    {
        public const ulong LightingValid = 0x228;
        public const ulong SkyboxValid = 0x28D;
    }

    public static class ScriptContext
    {
        public const ulong RequireBypass = 0x840;
    }

    public static class Seat
    {
        public const ulong Occupant = 0x1B0;
    }

    public static class Sky
    {
        public const ulong MoonAngularSize = 0x244;
        public const ulong MoonTextureId = 0xC8;
        public const ulong SkyboxBk = 0xF8;
        public const ulong SkyboxDn = 0x128;
        public const ulong SkyboxFt = 0x158;
        public const ulong SkyboxLf = 0x188;
        public const ulong SkyboxOrientation = 0x238;
        public const ulong SkyboxRt = 0x1B8;
        public const ulong SkyboxUp = 0x1E8;
        public const ulong StarCount = 0x248;
        public const ulong SunAngularSize = 0x24C;
        public const ulong SunTextureId = 0x218;
    }

    public static class SpecialMesh
    {
        public const ulong MeshId = 0xF8;
        public const ulong Offset = 0xB8;
        public const ulong Scale = 0xC4;
        public const ulong TextureId = 0x128;
    }

    public static class TaskScheduler
    {
        public const ulong JobEnd = 0xD0;
        public const ulong JobName = 0x18;
        public const ulong JobStart = 0xC8;
        public const ulong MaxFps = 0xB0;
        public const ulong Pointer = 0x879A6E8;
    }

    public static class Team
    {
        public const ulong TeamColor = 0xB8;
    }

    public static class Terrain
    {
        public const ulong GrassLength = 0x188;
        public const ulong MaterialColors = 0x430;
        public const ulong WaterColor = 0x178;
        public const ulong WaterReflectance = 0x190;
        public const ulong WaterTransparency = 0x194;
        public const ulong WaterWaveSize = 0x198;
        public const ulong WaterWaveSpeed = 0x19C;
    }

    public static class TextButton
    {
        public const ulong AutoButtonColor = 0x9C4;
        public const ulong ContentText = 0xDF8;
        public const ulong Font = 0x1138;
        public const ulong LineHeight = 0xF10;
        public const ulong LocalizedText = 0xDF8;
        public const ulong MaxVisibleGraphemes = 0x1144;
        public const ulong Modal = 0x9C5;
        public const ulong RichText = 0x100E;
        public const ulong Selected = 0x9C6;
        public const ulong Text = 0xDF8;
        public const ulong TextColor3 = 0x1120;
        public const ulong TextDirection = 0xFB0;
        public const ulong TextScaled = 0x1006;
        public const ulong TextSize = 0x114C;
        public const ulong TextStrokeColor3 = 0x112C;
        public const ulong TextStrokeTransparency = 0x1150;
        public const ulong TextTransparency = 0x1154;
        public const ulong TextTruncate = 0x1158;
        public const ulong TextWrapped = 0x1008;
        public const ulong TextXAlignment = 0x115C;
        public const ulong TextYAlignment = 0xF58;
    }

    public static class TextLabel
    {
        public const ulong ContentText = 0xB78;
        public const ulong Font = 0xEB8;
        public const ulong LineHeight = 0xC90;
        public const ulong LocalizedText = 0xB78;
        public const ulong MaxVisibleGraphemes = 0xEC4;
        public const ulong RichText = 0xD8E;
        public const ulong Text = 0xB78;
        public const ulong TextColor3 = 0xEA0;
        public const ulong TextDirection = 0xD30;
        public const ulong TextScaled = 0xD86;
        public const ulong TextSize = 0xECC;
        public const ulong TextStrokeColor3 = 0xEAC;
        public const ulong TextStrokeTransparency = 0xED0;
        public const ulong TextTransparency = 0xED4;
        public const ulong TextTruncate = 0xED8;
        public const ulong TextWrapped = 0xD88;
        public const ulong TextXAlignment = 0xEDC;
        public const ulong TextYAlignment = 0xCD8;
    }

    public static class Tool
    {
        public const ulong CanBeDropped = 0x4B8;
        public const ulong Enabled = 0x4B9;
        public const ulong Grip = 0x488;
        public const ulong GripForward = 0x4A0;
        public const ulong GripPos = 0x4AC;
        public const ulong GripRight = 0x488;
        public const ulong GripUp = 0x494;
        public const ulong ManualActivationOnly = 0x4BA;
        public const ulong RequiresHandle = 0x4BB;
        public const ulong Tooltip = 0x468;
    }

    public static class Types
    {
        public const ulong AllTypes = 0x8691438;
    }

    public static class Value
    {
        public const ulong Value = 0xB8;
    }

    public static class VehicleSeat
    {
        public const ulong MaxSpeed = 0x1C8;
        public const ulong Occupant = 0x1A8;
        public const ulong SteerFloat = 0x1D0;
        public const ulong ThrottleFloat = 0x1D8;
        public const ulong Torque = 0x1DC;
        public const ulong TurnSpeed = 0x1E0;
    }

    public static class VisualEngine
    {
        public const ulong Dimensions = 0xAE0;
        public const ulong FakeDataModel = 0xAC0;
        public const ulong Pointer = 0x811D0A0;
        public const ulong RenderView = 0xBF0;
        public const ulong ViewMatrix = 0x180;
    }

    public static class Workspace
    {
        public const ulong CurrentCamera = 0x498;
        public const ulong ReadOnlyGravity = 0x9B8;
        public const ulong World = 0x3F0;
    }

    public static class World
    {
        public const ulong AirProperties = 0x220;
        public const ulong Gravity = 0x210;
        public const ulong Primitives = 0x290;
        public const ulong WorldSteps = 0x708;
    }

    public enum ReflectionType
    {
        Void = 0x0,
        Bool = 0x1,
        Int = 0x2,
        Int64 = 0x3,
        Float = 0x4,
        Double = 0x5,
        String = 0x6,
        ProtectedString = 0x7,
        Instance = 0x8,
        Instances = 0x9,
        Ray = 0xA,
        Vector2 = 0xB,
        Vector3 = 0xC,
        Vector2Int16 = 0xD,
        Vector3Int16 = 0xE,
        Rect2d = 0xF,
        CoordinateFrame = 0x10,
        Color3 = 0x11,
        Color3uint8 = 0x12,
        UDim = 0x13,
        UDim2 = 0x14,
        Faces = 0x15,
        Axes = 0x16,
        Region3 = 0x17,
        Region3Int16 = 0x18,
        CellId = 0x19,
        GuidData = 0x1A,
        PhysicalProperties = 0x1B,
        BrickColor = 0x1C,
        SystemAddress = 0x1D,
        BinaryString = 0x1E,
        Surface = 0x1F,
        Enum = 0x20,
        Property = 0x21,
        Tuple = 0x22,
        ValueArray = 0x23,
        ValueTable = 0x24,
        ValueMap = 0x25,
        Variant = 0x26,
        GenericFunction = 0x27,
        WeakFunctionRef = 0x28,
        ColorSequence = 0x29,
        ColorSequenceKeypoint = 0x2A,
        NumberRange = 0x2B,
        NumberSequence = 0x2C,
        NumberSequenceKeypoint = 0x2D,
        InputObject = 0x2E,
        Connection = 0x2F,
        ContentId = 0x30,
        DescribedBase = 0x31,
        RefType = 0x32,
        QFont = 0x33,
        QDir = 0x34,
        EventInstance = 0x35,
        TweenInfo = 0x36,
        DockWidgetPluginGuiInfo = 0x37,
        PluginDrag = 0x38,
        Random = 0x39,
        PathWaypoint = 0x3A,
        FloatCurveKey = 0x3B,
        RotationCurveKey = 0x3C,
        SharedString = 0x3D,
        DateTime = 0x3E,
        RaycastParams = 0x3F,
        RaycastResult = 0x40,
        OverlapParams = 0x41,
        LazyTable = 0x42,
        DebugTable = 0x43,
        CatalogSearchParams = 0x44,
        OptionalCoordinateFrame = 0x45,
        CSGPropertyData = 0x46,
        UniqueId = 0x47,
        Font = 0x48,
        Blackboard = 0x49,
        Max = 0x4A,
    }

} // namespace RobloxOffsets
