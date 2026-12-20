# usage: set TAG and TGT before exec. Runs R0 start_test on client 1 (local or remote view from client 2).
D0 = 'D:/CodeProjects/UnrealProjects/BaseFPS/Docs/AnimationIssues/R0_Baseline/tools/'
for f in ['r0_common.py', 'r0_analyze.py', 'r0_start.py']:
    exec(open(D0 + f).read(), globals())
D = OUT_DIR
WORLD = '/Game/BaseFPS/Maps/UEDPIE_%d_L_Sandbox.L_Sandbox' % (1 if TGT == 'local' else 2)
TARGET = TGT
