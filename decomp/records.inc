; records.inc - the game's records, as in the C (game/*.h). [si + Player.health] is his health.

; ---- the fight ----
struc Player
.x              resw 1          ; in the stage
.y              resw 1          ; 200 on the floor
.obj            resw 1          ; their object
.score          resd 1
.flags          resw 1
.flags2         resw 1
.push           resw 1
.part_x         resw 1          ; 65536ths of their place, in a jump
.part_y         resw 1
.health         resb 1          ; 100 to 0
.health_drawn   resb 1          ; what the bar shows
.health_shown   resb 1
.controls       resb 1
.last_move      resb 1
.dizzy          resb 1          ; goes up with each hit; from 32h they are dizzy
.wait           resb 1          ; computer: frames to the next choice
.block_wait     resb 1
.level          resb 1          ; how good the computer is, 0 to 7
.unused         resb 1
.hit_by         resb 1          ; the move that hit them
.freeze         resb 1          ; frames to stand still
.hit_time       resb 1
.stun_next      resb 1
.stun           resb 1          ; frames before they can do anything
endstruc

struc Side
.fighter        resb 1          ; times 2
.wins           resb 1          ; rounds
.beaten         resb 1          ; opponents
.unused         resb 1
.level          resb 1          ; how good the computer is against them, 0 to 7
.versus_level   resb 1
endstruc

struc Box
.used           resb 1          ; FFh
.size           resb 1
.left           resw 1
.top            resw 1
.right          resw 1
.bottom         resw 1
endstruc

struc Hitter
.player         resw 1
.boxes          resw 1
.obj            resw 1
.unused         resw 1
; and the other one, who comes next
.other_player   resw 1
.other_boxes    resw 1
.other_obj      resw 1
endstruc

; ---- everything that moves ----
struc Object
.x              resw 1          ; in the stage, or from .on
.y              resw 1
.sprite         resw 1
.on             resw 1          ; the object it goes with
.off_x          resw 1          ; and how far from it
.off_y          resw 1
.run            resw 1          ; its routine for each frame
.behind         resw 1          ; a block for the picture behind it
.behind_size    resw 1
.drawn_x        resw 1          ; where that goes back to
.drawn_y        resw 1
.drawn_wide     resw 1
.drawn_high     resw 1
.colours        resw 1          ; the first of its 16, twice: 7070h is 70h
.flags          resw 1
.facing         resb 1          ; 4: to the left
.depth          resb 1          ; higher is further back
endstruc

; What an object's own routine keeps comes after that, from 20h
struc Fighter, 0x20
.animation      resw 1          ; the one they are in, in the fighter's animations
.speed_x        resd 1          ; 65536ths
.speed_y        resd 1
.unused         resw 1
.floor          resw 1          ; where they land
.steps          resw 1          ; left in this leap
.rise           resw 1          ; the speed up at first, times 8
.frame          resb 1          ; times 4
.hit_action     resb 1          ; the action that has hit the car
.frame_way      resb 1          ; in a jump: 4 the frames go forwards, -4 back
.pose           resb 1          ; the sprites and boxes shown
.player         resb 1          ; 0 or 1
.fighter        resb 1          ; times 2
.state          resb 1
.action         resb 1          ; times 4
.sub            resb 1
.old_action     resb 1
.old_sub        resb 1
.move           resb 1
endstruc

struc Shot, 0x20
.x              resw 1
.y              resw 1
.hit_run        resw 1          ; its routine from when it hits
.owner          resw 1          ; the object of the fighter. Pieces: their list
.hit            resb 1
.speed          resb 1
.unused         resb 1
.step           resb 1          ; which sprite
.move           resb 1          ; the one it counts as
endstruc

struc Star, 0x20
.left           resb 1          ; frames
.unused         resb 3
.player         resw 1
endstruc

struc Intro, 0x20
.path           resw 1
.at             resw 1
.wait           resb 1          ; frames to the next step. 0: it stays
.every          resb 1          ; how many each has
endstruc

struc OwnCursor, 0x20
.cursor         resw 1
endstruc

struc Dot, 0x20
.x              resw 1
.y              resw 1
.stick          resw 1
endstruc

; ---- bonus rounds ----
struc Barrel, 0x20
.part_x         resw 1          ; 65536ths of its place
.unused         resw 1
.hit_run        resw 1
.state          resb 1
.turn           resb 1          ; which way up, times 2
.hit            resb 1
.bounces        resb 1          ; left
.bounces_most   resb 1
.unused_2       resb 1
.y              resd 1          ; 65536ths, and the speeds too
.speed_x        resd 1
.speed_y        resd 1
endstruc

struc CarBody, 0x20
.x              resw 1
.y              resw 1
.unused         resb 9
.unused_2       resb 1
endstruc

struc Wheel, 0x20
.unused         resw 1
.y              resw 1
.next_speed     resw 1          ; up after the next bounce, times 2
.speed_x        resw 1
.speed_y        resd 1          ; 65536ths
endstruc

struc Smoke, 0x20
.unused         resw 1
.y              resw 1
.unused_2       resw 4
.puffs          resb 1          ; before it goes somewhere else
.step           resb 1          ; times 2
endstruc

struc Drum, 0x20
.x              resw 1          ; the middle of its shaking
.y              resw 1
.hit_run        resw 1
.moves          resw 1          ; how it moves, the last first. When it breaks, its pieces
.hit            resb 1
.unused         resb 2
.step           resb 1
.row            resb 1          ; 1 to 3
.column         resb 1          ; and 1 to its row
.hits           resb 1
.dents          resb 1          ; it breaks at the third
endstruc

struc Flame, 0x20
.unused         resw 2
.hit_run        resw 1
.unused_2       resw 1
.hit            resb 1
.unused_3       resb 2
.step           resb 1
.unused_4       resb 2
.rounds         resb 1
endstruc

struc Pieces
.flags          resw 1
.x              resw 1
.y              resw 1
.sprite         resw 1
.left_x         resw 1          ; the same, facing left
.left_y         resw 1
.left_sprite    resw 1
endstruc

; ---- controls ----
struc Controls
.kind           resw 1
.kind_before    resw 1
.now            resb 1          ; directions held, and buttons newly pressed
.seen           resb 1
.state          resb 1
.last           resb 1          ; held
.buttons        resb 1          ; pressed since they last chose a move
endstruc

struc Stick
.buttons        resb 1          ; bits of the game port: 10h to 80h its buttons, 1 to 8 its lines
.line_x         resb 1
.line_y         resb 1
.now            resb 1
.reach_x        resw 1          ; x and y go to plus and minus these
.reach_y        resw 1
.dead           resw 1          ; so far from the centre is nothing yet
.read_x         resw 1
.read_y         resw 1
.x              resw 1
.y              resw 1
.centre_x       resw 1
.centre_y       resw 1
endstruc

struc Log
.place          resb 1          ; the entry it is at
.size           resb 1          ; and how many there are
.first          resw 1          ; the entries
.at             resw 1          ; and the one it is at
.time           resw 1
.held           resb 1
endstruc

struc Entry
.time           resw 1
.held           resb 1
.unused         resb 1
endstruc

; ---- screens ----
struc Item
.sprite         resw 1
.x              resw 1
.y              resw 1
.colours        resw 1
.up             resb 1          ; the next one that way
.down           resb 1
.left           resb 1
.right          resb 1
endstruc

struc Cursor
.fighter        resb 1
.at             resb 1          ; the place, or nowhere
.drawn          resb 1          ; the place whose large face is there now
.picks          resb 1          ; FFh, then 0: chosen
endstruc

struc Flag
.x              resb 1
.y              resb 1
.add_x          resb 1
.add_y          resb 1
endstruc

struc HighScore
.place          resb 4          ; "1ST "
.name           resb 10
.score          resd 1
endstruc

struc Scene
.text           resw 1
.picture        resw 1
.text_y         resw 1
endstruc

struc Picture
.res            resw 1
.wide           resw 1
.high           resw 1
.palette        resw 1
endstruc

struc String
.x              resw 1
.y              resw 1
.wide           resw 1
.high           resw 1
.flags          resw 1
.behind         resw 1          ; a block: what was behind it
.font           resw 1
.text           resw 1
endstruc

struc Font
.res            resw 1
.char_size      resw 1          ; bytes from one character to the next
.wide           resb 1
.high           resb 1
.first          resb 1          ; the first character it has
endstruc

struc IndexEntry
.flags          resb 1
.place          resw 1          ; in its file, 3 bytes
.place_high     resb 1
.size           resw 1          ; in the file
.name           resb 11
endstruc

struc DataFile
.name           resb 14
.handle         resw 1
endstruc

struc ResEntry
.seg            resw 1          ; the memory it is in
.used           resw 1          ; when it was last used, 3 bytes
.used_high      resb 1
.place          resw 1          ; in its file, 3 bytes
.place_high     resb 1
.size           resw 1          ; in the file
.flags          resb 1
endstruc

struc Setting
.at             resw 1          ; a variable, or a routine
.value          resw 1          ; what it is set to, or given
endstruc

; ---- animations ----
struc Animation
.frames         resw 1
.kind           resb 1
.hurt_pose      resb 1
endstruc

struc AniFrame
.pose           resb 1          ; FFh: none
.move_x         resb 1
.move_y         resb 1
.flips          resb 1
endstruc

struc Pose                      ; two sprites and four boxes
.sprite         resw 1
.x              resw 1
.y              resw 1
.x_turned       resw 1          ; facing the other way
.sprite_2       resw 1
.x_2            resw 1
.y_2            resw 1
.x_turned_2     resw 1
.boxes          resw 12
.sizes          resb 2          ; 4 bits for each box
endstruc

struc PoseBox
.x              resw 1
.y              resw 1
.x_turned       resw 1
endstruc

struc BoxSize
.n              resw 1
.wide           resw 1
.high           resw 1
endstruc

struc Corner                    ; of a shape
.x              resw 1
.y              resw 1
endstruc

struc Offset
.x              resb 1
.y              resb 1
endstruc

struc MoveAction                ; what a move looks like
.action         resb 1
.sub            resb 1
endstruc

struc TurnedFighter             ; those whose steps are not the usual ones
.move           resb 1
.unused         resb 1
.routine        resw 1
endstruc

struc FlamePlace
.sprite         resw 1
.y              resw 1
endstruc

struc CarPart
.strength       resb 1          ; hits it takes
.left           resb 1
endstruc

; ---- the picture ----
struc SpriteHead
.wide           resb 1
.high           resb 1
endstruc

struc Span                      ; of a line, what has changed
.from           resw 1
.to             resw 1
endstruc

struc StageInfo
.colours        resw 1
.camera_max     resw 1
.top            resw 10         ; its picture, in strips
.bottom         resw 10
endstruc

struc Extra                     ; something else drawn over the stage
.draw           resw 1
.restore        resw 1
endstruc

; ---- more of the controls ----
struc SpecialStep               ; of a special move
.time           resw 1
.held           resb 1
endstruc

struc KeyUse
.key            resb 1
.does           resb 1
endstruc

struc ItemRow
.items          resw 1
.pressed        resw 1          ; the routine for it
endstruc

; ---- memory ----
struc Buffer
.seg            resw 1
.page           resw 1          ; whose block is in it. FFFFh: nobody's
endstruc

struc XmsMove                   ; as the driver wants it
.size           resd 1
.from           resw 1          ; a handle, or 0 for DOS memory
.from_at        resd 1
.to             resw 1
.to_at          resd 1
endstruc

struc LzwString
.at             resw 1
.length         resw 1
endstruc

; ---- when it stops with an error ----
struc DumpWord
.word           resw 1
.place          resw 1          ; in the text
endstruc

struc DumpMemory
.at             resw 1
.seg            resw 1
.place          resw 1
endstruc

; ---- music ----
struc MidiHead
.id             resb 4          ; "MThd"
.size           resd 1
endstruc

struc MidiSong
.format         resw 1
.tracks         resw 1
.beat           resw 1
endstruc

struc MidiNote
.note           resb 1
.loudness       resb 1
endstruc

struc VoiceSlots
.first          resb 1
.second         resb 1          ; below 0: it has one operator
endstruc

struc FmOperator
.scaling        resb 1
.multiplier     resb 1
.feedback       resb 1
.attack         resb 1
.sustain        resb 1
.sustains       resb 1
.decay          resb 1
.release        resb 1
.level          resb 1
.tremolo        resb 1
.vibrato        resb 1
.rate_scaling   resb 1
.adds           resb 1          ; not FM: both are heard
.wave           resb 1
endstruc
