"""Orthographic shot list for the 4.12-metre Bellfounder."""
# Negative viewing azimuth looks towards the actor's hammer side.
ANGLES=[('front',0),('right_three',-45),('right',-90),('rear_right',-135),
        ('back',180),('rear_left',135),('left',90),('left_three',45)]
BODY=[(key,deg,0,'body','idle',0.) for key,deg in ANGLES]
BODY+=[('body_high',0,25,'body','idle',0.),('body_low',0,-10,'body','idle',0.),
       ('body_rear_high',180,25,'body','idle',0.)]
HEAD=[('mask_'+key,deg,0,'mask','idle',0.) for key,deg in ANGLES]
HEAD+=[('mask_high',0,35,'mask','idle',0.),('mask_low',0,-25,'mask','idle',0.),
       ('mask_crown',0,89.99,'mask','idle',0.)]
DETAIL=[
    ('eyes',-13,0,'face','idle',0.),
    ('lip',22,-3,'break','idle',0.),
    ('foot',6,6,'heel','idle',0.),
    ('clapper',-16,5,'mallet','idle',0.),
    ('grasp',5,12,'hand','idle',0.),
    ('arrival',-16,9,'body','spawn',.5833333333),
    ('walk_right',-72,1,'body','walk',.133333333),
    ('walk_left',44,5,'body','walk',.633333333),
    ('hit',-15,6,'body','hit_heavy',.133333333),
    ('fracture',-16,9,'body','staggered',.116666667),
    ('knee',14,6,'body','staggered',.883333333),
    ('fallen',31,12,'body','death',1.5),
]
COMBAT=[
    ('toll_raise',-12,5,'swing','foundry_toll',1.166666667),
    ('toll',-16,5,'swing','foundry_toll',1.50),
    ('strike',-4,6,'strike','foundry_toll',1.50),
    ('echo',8,5,'body','foundry_echo',.8333333333),
    ('echo_contact',-63,4,'swing','foundry_echo',1.35),
    ('sweep_wind',-8,13,'sweep','foundry_sweep',.6666666667),
    ('sweep_start',0,16,'sweep','foundry_sweep',1.),
    ('sweep_mid',0,16,'sweep','foundry_sweep',1.175),
    ('sweep_end',0,16,'sweep','foundry_sweep',1.35),
    ('crush_raise',-48,4,'lift','foundry_crush',1.033333333),
    ('crush',-48,4,'lift','foundry_crush',1.25),
    ('recoil',-48,4,'lift','foundry_crush',1.316666667),
    ('landing',-68,2,'impact','foundry_crush',1.25),
]
STUDIES={'body':BODY,'head':HEAD,'detail':DETAIL,'combat':COMBAT}
