import base64
OUTDIR = 'D:/CodeProjects/UnrealProjects/BaseFPS/Docs/AnimationIssues/R0_Baseline/'
P1 = '/Game/BaseFPS/Maps/UEDPIE_1_L_Sandbox.L_Sandbox'
P2 = '/Game/BaseFPS/Maps/UEDPIE_2_L_Sandbox.L_Sandbox'

def p1_pc():
    return unreal.GameplayStatics.get_player_controller(unreal.find_object(None, P1), 0)

def remote_p1():
    global WORLD, TARGET
    WORLD = P2
    TARGET = 'remote'
    return ctx()

async def shot(name, w, pawn, offset, yaw, pitch=-5.0, fov=55.0, w_px=800, h_px=600):
    l = pawn.get_actor_location()
    cam = {'location': {'x': l.x + offset[0], 'y': l.y + offset[1], 'z': l.z + offset[2]},
           'rotation': {'pitch': pitch, 'yaw': yaw, 'roll': 0}, 'fOV': fov}
    r = await call_tool('SceneCaptureToolset.SceneCaptureToolset.Capture', world=w, camera=cam, mode='Lit',
                        options={'width': w_px, 'height': h_px})
    p = OUTDIR + name + '.png'
    open(p, 'wb').write(base64.b64decode(r['image']['data']))
    return p
