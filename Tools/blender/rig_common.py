# Shared helpers for the Spider-Man animation rig (Art/SpiderMan_Rig.blend, built by rig_build.py): bone lookup on the
# Mixamo deform rig, the body frame (forward / up / right from the rest pose) and world-space pose setting.
import math

import bpy
from mathutils import Matrix, Vector

RIG_BLEND = r'C:/Users/ASUS/spiderbench-ue/Art/SpiderMan_Rig.blend'
U = Vector((0, 0, 1))


class Rig:
    def __init__(self, arm):
        self.arm = arm
        self.W = arm.matrix_world.copy()
        self.pb = arm.pose.bones
        self.F = self.head('LeftToeBase') - self.head('LeftFoot')
        self.F.z = 0
        self.F.normalize()
        self.R = self.F.cross(U).normalized()
        if (self.head('RightArm') - self.head('Hips')).dot(self.R) < 0:
            self.R = -self.R

    def bn(self, n):
        for k in (n, 'mixamorig:' + n, 'mixamorig_' + n):
            if k in self.arm.data.bones:
                return k
        raise KeyError(n)

    def head(self, n):
        return self.W @ self.arm.data.bones[self.bn(n)].head_local

    def tail(self, n):
        return self.W @ self.arm.data.bones[self.bn(n)].tail_local

    def p(self, n):
        return self.pb[self.bn(n)] if not n.startswith(('CTL_', 'POLE_', 'MCH_')) else self.pb[n]

    def set_world(self, n, M):
        self.p(n).matrix = self.W.inverted() @ M
        bpy.context.view_layer.update()

    def world(self, n):
        bpy.context.view_layer.update()
        return self.W @ self.p(n).matrix

    def pose_head(self, n):
        bpy.context.view_layer.update()
        return self.W @ self.p(n).head

    def side(self, S):
        return self.R if S == 'Right' else -self.R


def smooth(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)
