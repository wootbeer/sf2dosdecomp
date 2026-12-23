; records.inc - the game's records, as in the C (game/*.h). [si + Player.health] is his health.

; ---- scan codes: key_state + SC_... is FFh while that key is held ----
SC_ESC          equ 0x01
SC_R            equ 0x13
SC_ENTER        equ 0x1C
SC_CTRL         equ 0x1D
SC_S            equ 0x1F
SC_LEFT_SHIFT   equ 0x2A
SC_X            equ 0x2D
SC_M            equ 0x32
SC_RIGHT_SHIFT  equ 0x36
SC_ALT          equ 0x38
SC_F1           equ 0x3B
SC_F2           equ 0x3C
SC_F5           equ 0x3F
SC_F6           equ 0x40
SC_DEL          equ 0x53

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
.size           resw 1
.size_high      resb 1
.place          resw 1
endstruc
