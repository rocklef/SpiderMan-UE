# Prints length / frame count / root motion of the clips the traversal animation picks from.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/traversal/clip_lengths.py
import unreal
BASE = '/Game/Character/TraversalClips/'
names = ['WebPullSwing_L_1', 'WebPullSwing_L_2', 'WebPullSwing_R', 'WebShotSwing_L', 'WebShotSwing_R', 'WebShotSwing_R1',
         'WebSwingShot_VideoPose', 'FlyPose_Straight', 'FlyPose_Straight1', 'FlyPose_Twirl', 'FlyPose_End', 'HorizontalSwirl',
         'HorizontalSwirl1', 'HorizontalSwirl2', 'VerticalSwirl', 'VerticalSwirl1', 'VerticalSwirl26', 'FlyPoseTwirl', 'Floating',
         'Flair', 'MyFlail1', 'Falling_Idle', 'DynamicJumpPose', 'HighJumpPose', 'ZipPull', 'ZipStartFromPerch_F', 'EndSwing',
         'LowCrawl_F', 'LowCrawl_B', 'LowCrawl_L', 'LowCrawl_R', 'LowCrawl_FL', 'LowCrawl_FR', 'LowCrawl_BL', 'LowCrawl_BR',
         'CrawlIdle_B', 'CrawlIdle_L', 'CrawlIdle_R', 'LowCrawl_LF', 'LowCrawl_RF', 'RunningDownWall']
for n in names:
    a = unreal.EditorAssetLibrary.load_asset(BASE + n)
    if not a:
        unreal.log('SB_LEN %s MISSING' % n); continue
    unreal.log('SB_LEN %s len=%.2fs' % (n, a.get_play_length()))
