package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"math"
	"time"
)

type walkState struct {
	sequence, speed             int32
	commands                    string
	last                        int64
	busy, battle, follower      bool
	members                     [4]session.ID
	candidates                  []partyCandidate
	riding                      bool
	remaining, cost             int32
	extraCost                   bool
	sample                      time.Time
	x, y, floor, distance, fast int32
}

var offsets = [8][2]int32{{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}}

func cell(p *link) game.Cell {
	r := p.recipient
	return game.Cell{Map: r.Scene.Map, Floor: r.Scene.Floor, X: r.X, Y: r.Y}
}
func point(c game.Cell) resource.Point {
	return resource.Point{Location: resource.Location{Group: int(c.Map), Floor: uint32(c.Floor)}, X: int(c.X), Y: int(c.Y)}
}
func (s *server) contains(c game.Cell) bool {
	m := s.cfg.data.FindMap(point(c).Location)
	return m != nil && c.X >= 0 && c.Y >= 0 && int(c.X) < m.Width && int(c.Y) < m.Height
}
func (s *server) motion(p *link, v *player, event int) {
	s.watchGround(p, v, event)
	a := &v.login.State
	r := fmt.Sprintf("%s|%d|%d|%d|%d", protocol.Number(int32(v.presence.Object.Number())), a.X, a.Y, event, a.Dir)
	if event == 1 {
		r += fmt.Sprintf("|%d", v.walk.speed)
	}
	s.viewers(p.recipient, false, func(q *link, _ *player) {
		if event != 50 || q != p {
			if !q.batch.Motion(r) {
				q.entry.Closing = true
			}
		}
	})
}
func (s *server) stepPlayer(p *link, v *player, dir int) bool {
	return s.stepPlayerAt(p, v, dir, time.Now())
}
func (s *server) stepPlayerAt(p *link, v *player, dir int, now time.Time) bool {
	before := p.recipient
	c := cell(p)
	c.X += offsets[dir][0]
	c.Y += offsets[dir][1]
	if !s.contains(c) {
		return false
	}
	a := &v.login.State
	pt := point(c)
	blocked, refresh, obstacle := s.stepObjects(c)
	if !v.walk.follower && (blocked || !s.cfg.data.CanStep(pt.Location, int(a.X), int(a.Y), dir)) {
		a.Dir = int32(dir)
		s.motion(p, v, 1)
		v.walk.commands = ""
		s.motion(p, v, 51)
		if obstacle != nil && obstacle.State.WhichType == 40 {
			run := eventRun{server: s, p: p, v: v, n: obstacle, now: now}
			run.encounter(obstacle.Definition.Argument, 1)
		}
		return false
	}
	if !s.world.Objects.Move(v.presence.Object, c) {
		return false
	}
	p.recipient.X, p.recipient.Y = c.X, c.Y
	a.X, a.Y, a.Dir = c.X, c.Y, int32(dir)
	a.WalkCount++
	if !v.walk.follower && v.displaySlot >= 0 {
		if v.petFrame != -1 {
			v.petDirection = v.petFrame ^ 4
		}
		v.petFrame = a.Dir ^ 4
	}
	if refresh {
		if packet, err := s.cellPacket(c); err == nil {
			s.sendSelection(p, []byte(packet))
		}
	}
	if s.visibilityChange(p, before) != nil {
		p.entry.Closing = true
	}
	s.motion(p, v, 1)
	ar := &v.area
	if ar.Override8A4 > 0 {
		ar.Override8A4--
		if ar.Override8A4 == 0 {
			ar.Override89C, ar.Override8A0 = 0, 0
			s.sendSelection(p, []byte(textPacket("Zd", s.cfg.messages[1339])))
		}
	}
	prev := *ar
	if !v.updateArea(s.cfg.data, pt) {
		ar.Values = [2]int32{}
		ar.Transition, ar.Previous = 0, 0
	}
	if ar.Values[0] != prev.Values[0] {
		s.sendSelection(p, []byte(Numbers("OaHi", ar.Values[:]...)))
	} else {
		ar.Transition, ar.Previous = prev.Transition, prev.Previous
	}
	if !v.walk.follower {
		a.OtherFlags &^= 0x10
	}
	if s.itemRoll != nil {
		roll := s.itemRoll(0, 9999)
		if roll >= 0 && roll <= 9999 && ar.Values[1] > 0 && !refresh && !v.walk.follower && !v.walk.battle && a.OtherFlags&8 == 0 && ar.Previous*100 > int32(roll) {
			ar.Transition, ar.Previous = 0, ar.Values[0]
			if _, code := s.createEncounter(p, game.EncounterRequest{}, now); code == 0 {
				v.walk.commands = ""
			}
		}
	}
	if ar.Transition < 6 {
		ar.Transition++
	} else if ar.Previous < ar.Values[1] {
		ar.Previous++
	}
	w := &v.walk
	if w.riding {
		w.remaining--
		w.cost++
		if w.extraCost {
			w.cost++
		}
		if w.remaining < 0 {
			if out := s.dismount(p, v); out != "" {
				s.sendSelection(p, []byte(out))
			}
		}
	}
	return true
}
func toward(dx, dy int32) int {
	for i, d := range offsets {
		if d[0] == min(1, max(-1, dx)) && d[1] == min(1, max(-1, dy)) {
			return i
		}
	}
	return -1
}
func (s *server) walkParty(p *link, v *player, dir int) {
	s.walkPartyAt(p, v, dir, time.Now())
}
func (s *server) walkPartyAt(p *link, v *player, dir int, now time.Time) {
	old := cell(p)
	if !s.stepPlayerAt(p, v, dir, now) || v.walk.follower {
		return
	}
	for i, id := range v.walk.members {
		if id == (session.ID{}) {
			continue
		}
		q := s.links[id.Slot]
		m := s.observer(q)
		if m == nil || q.entry.ID != id || !m.walk.follower || q.recipient.Scene != p.recipient.Scene {
			if stale := s.saves.players[id]; stale != nil && stale.walk.follower && q != nil && q.entry.ID == id {
				packet := s.leaveParty(q, stale)
				if m != nil && packet != "" {
					s.sendSelection(q, []byte(packet))
				}
				continue
			}
			v.walk.members[i] = session.ID{}
			continue
		}
		c := cell(q)
		if d := toward(old.X-c.X, old.Y-c.Y); d >= 0 {
			s.stepPlayerAt(q, m, d, now)
		}
		old = c
	}
	q, linked := s.followPeer(v.companion)
	if linked == nil || linked.walk.battle {
		return
	}
	c := cell(q)
	dx, dy := old.X-c.X, old.Y-c.Y
	if c.Map != old.Map || c.Floor != old.Floor || dx < -1 || dx > 1 || dy < -1 || dy > 1 {
		s.transferPlayers(q, point(cell(p)), now, false, nil)
		return
	}
	if d := toward(dx, dy); d >= 0 {
		s.stepPlayerAt(q, linked, d, now)
		a := &linked.login.State
		s.sendSelection(q, []byte(Numbers("QBt", a.X, a.Y, a.Dir)))
	}
}
func (s *server) verifyWalk(p *link, v *player, x, y int32) {
	c := cell(p)
	c.X, c.Y = x, y
	a := &v.login.State
	if v.walk.follower || x == a.X && y == a.Y || !s.contains(c) {
		return
	}
	dx, dy := x-a.X, y-a.Y
	if dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1 {
		s.walkParty(p, v, toward(dx, dy))
		return
	}
	v.walk.commands = ""
	s.sendSelection(p, []byte(Numbers("QBt", a.X, a.Y, a.Dir)))
}
func (s *server) advanceWalk(p *link, v *player, now time.Time) {
	w := &v.walk
	if w.commands == "" || p.entry.Closing {
		return
	}
	b := w.commands[0]
	w.commands = w.commands[1:]
	w.last = now.UnixMicro()
	if b >= 'a' && b <= 'h' {
		s.walkPartyAt(p, v, int(b-'a'), now)
		return
	}
	v.login.State.Dir = int32((b - 'a') & 7)
	s.motion(p, v, 50)
	if reply := s.interactNPC(p, v, "", 2, false, true, now); reply != "" {
		s.sendSelection(p, []byte(reply))
	}
}
func (s *server) tickWalk(t game.Tick) error {
	if t.Draining {
		return nil
	}
	now := t.GameTime()
	s.watchTime = int32(now.Unix())
	s.world.EachPlayer(func(actor game.Actor) {
		p := s.links[actor.Session.Slot]
		v := s.observer(p)
		if v == nil || p.entry.ID != actor.Session || p.owner != actor.Key {
			return
		}
		s.expireInventory(p, v, int32(now.Unix()))
		if s.observer(p) != v {
			return
		}
		if v.walk.riding && v.timers.Fever != 0 {
			v.walk.extraCost = v.timers.Active(&v.login.State, int32(now.Unix()), false)
			if !v.walk.extraCost {
				s.sendSelection(p, []byte(Numbers("MTg", v.login.State.FeverHaveTime, 0)))
			}
		}
		w := v.walk
		interval := v.login.State.WalkInterval
		if w.commands != "" && (w.speed == 0 && interval < 0 || w.speed != 0 && float32(int32(now.UnixMicro()-w.last)) >= float32(interval)*(100000/float32(w.speed))) {
			s.advanceWalk(p, v, now)
		}
		if s.observer(p) == v {
			s.tickPeriodic(p, v, int32(now.Unix()))
		}
	})
	return nil
}
func (w *walkState) tooFast(c game.Cell, now time.Time, limit int32) bool {
	defer func() { w.x, w.y, w.floor, w.sample = c.X, c.Y, c.Floor, now }()
	if w.x == 0 || w.floor != c.Floor {
		return false
	}
	delta := w.x - c.X
	if w.x == c.X {
		delta = w.y - c.Y
	}
	distance := math.Abs(float64(delta))
	elapsed := 3.0
	if now.Unix()-w.sample.Unix() < 3 {
		elapsed = now.Sub(w.sample).Seconds()
		if elapsed <= 0 {
			elapsed = 1
		}
	}
	defer func() { w.distance += int32(distance) }()
	if !w.sample.IsZero() && distance/elapsed > 4.85 {
		w.fast++
		return w.distance > limit && w.distance != 0 && w.fast*100/w.distance > 25
	}
	return false
}
func (s *server) receiveWalk(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return failed, nil
	}
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	cmd := protocol.Unescape(protocol.Field(q.fields, 3))
	w := &v.walk
	cfg := s.cfg.setup.Numbers
	guard := cfg["anitcheatingflg"] != 0
	c := cell(p)
	c.X, c.Y = n(1), n(2)
	if guard && w.tooFast(c, q.now, cfg["highspeedmovenum"]) {
		q.entry.Closing = true
		return handled, nil
	}
	if len(cmd) > 32 || (!w.busy && !w.battle && n(4) == w.sequence && w.follower && cmd != "" && cmd[0] >= 'a' && cmd[0] <= 'h') {
		if guard {
			q.entry.Closing = true
		}
		return handled, nil
	}
	if v.stallID != 0 || w.busy || w.battle || n(4) != w.sequence {
		return handled, nil
	}
	w.commands = cmd
	w.last = q.now.UnixMicro()
	s.verifyWalk(p, v, c.X, c.Y)
	if !w.follower && w.commands != "" {
		c = cell(p)
		x, y := c.X, c.Y
		for i := 0; i < len(w.commands); i++ {
			if b := w.commands[i]; b >= 'a' && b <= 'h' {
				d := offsets[b-'a']
				x += d[0]
				y += d[1]
			}
		}
		packet, err := s.projected(c, x, y)
		if err != nil {
			return failed, nil
		}
		if packet != "" {
			s.sendSelection(p, []byte(packet))
		}
	}
	s.advanceWalk(p, v, q.now)
	return handled, nil
}

func (s *server) stepObjects(c game.Cell) (blocked, refresh bool, obstacle *game.NPC) {
	for i, h := range s.world.Objects.At(c) {
		if i >= 512 {
			break
		}
		o, _ := s.world.Objects.Get(h)
		if o.Fields[0] == 4 {
			refresh = true
		}
		a := s.world.Objects.Appearance(h)
		if a.NPC == nil {
			continue
		}
		k := a.NPC.WhichType
		if k == 7 {
			refresh = true
			continue
		}
		if uint32(k-1) >= 3 && (a.Event == 2 || k != 40 && a.Event == 1) {
			return true, refresh, s.world.NPC(h)
		}
	}
	if _, ok := s.cfg.data.Exit(point(c)); ok {
		refresh = true
	}
	return
}
