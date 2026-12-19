package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
)

func (c *gmCall) dungeon() string {
	s := c.s
	d, w := s.cfg.data, &s.dungeonWorkers
	a := &c.v.login.State
	if c.args != "" && c.name != "makedungeon" && c.name != "deldungeon" && c.name != "dungeonlist" {
		return c.fail("unexpected arguments")
	}
	switch c.name {
	case "deldungeonflg":
		seq := a.DungeonClears
		c.target += fmt.Sprintf(" cleared_sequences=%d/%d/%d", seq[0], seq[1], seq[2])
		a.DungeonClears = [3]int32{-1, -1, -1}
		return textPacket("Zd", "Dungeon clear history reset.")
	case "makedungeon":
		id, ok := gmNumber(c.args)
		if !ok {
			return c.fail("invalid dungeon config id")
		}
		c.target = fmt.Sprintf("dungeon_config=%d", id)
		if w.Queue == nil {
			return c.fail("dungeon workers unavailable")
		}
		if !w.Queue.Enqueue(id) {
			return c.fail("dungeon queue full")
		}
		return textPacket("Zd", fmt.Sprintf("Dungeon config %d queued.", id))
	case "stopdungeon":
		c.target = "dungeon workers"
		if w.Queue == nil {
			return c.fail("dungeon workers unavailable")
		}
		w.ClaimsDisabled = true
		return textPacket("Zd", "Dungeon workers stopped taking new jobs.")
	case "deldungeon":
		args := strings.Fields(c.args)
		const invalid = "invalid dungeon arguments"
		if len(args) != 3 {
			return c.fail(invalid)
		}
		group, ok := gmNumber(args[0])
		id, valid := gmNumber(args[1])
		seq, parsed := gmNumber(args[2])
		if args[2] == "-1" {
			seq, parsed = -1, true
		}
		if !ok || !valid || !parsed {
			return c.fail(invalid)
		}
		c.target = fmt.Sprintf("group=%d dungeon_config=%d sequence=%d", group, id, seq)
		if group != 1 {
			return c.fail("unsupported dungeon group")
		}
		if d.Dungeons == nil {
			return c.fail("dungeon service unavailable")
		}
		if !s.closeDungeon(d.Dungeons.Lifetime(resource.DungeonKey{Config: id, Sequence: seq}), c.q.now) {
			return c.fail("dungeon missing or cleanup failed")
		}
		return textPacket("Zd", fmt.Sprintf("Dungeon %d sequence %d closed.", id, seq))
	case "dungeonlist":
		if d.Dungeons == nil {
			return c.fail("dungeon data unavailable")
		}
		first := map[resource.DungeonKey]uint32{}
		for loc, m := range d.Maps {
			if loc.Group != 1 || m == nil || loc.Floor > 1<<31-1 {
				continue
			}
			k := resource.DungeonKey{Config: m.DungeonID, Sequence: m.Sequence}
			if old, ok := first[k]; !ok || loc.Floor < old {
				first[k] = loc.Floor
			}
		}
		var out strings.Builder
		shown := 0
		for _, k := range d.Dungeons.Keys() {
			e := d.Dungeons.Lifetime(k)
			floor, ok := first[k]
			if !ok || e == nil || e.Exit.Floor == 666 {
				continue
			}
			x := e.Exit
			out.WriteString(textPacket("Zd", fmt.Sprintf("(%s) :Entrance (%d:%d:%d:%d), Floor (%d)", e.Name, x.Group, x.Floor, x.X, x.Y, floor)))
			shown++
		}
		c.target = fmt.Sprintf("shown=%d", shown)
		return out.String() + textPacket("Zd", "dungeonlist OK")
	}
	c.target += fmt.Sprintf(" floor=%d", a.Floor)
	if a.MapID != 1 {
		if c.name == "deldungeon2" {
			c.result = "not in a dungeon"
			return s.mailNotice(614, "")
		}
		return c.fail("not in a dungeon")
	}
	m := d.FindMap(resource.Location{Group: 1, Floor: uint32(a.Floor)})
	if m == nil && c.name == "deldungeon2" {
		return c.fail("dungeon floor missing")
	}
	if m == nil {
		return c.fail("dungeon instance missing")
	}
	k := resource.DungeonKey{Config: m.DungeonID, Sequence: m.Sequence}
	e := d.Dungeons.Lifetime(k)
	if e == nil {
		return c.fail("dungeon instance missing")
	}
	if c.name == "deldungeon2" {
		if len(s.dungeonExpiry) >= 256 {
			return c.fail("dungeon expiry queue full")
		}
		s.dungeonExpiry = append(s.dungeonExpiry, e)
		c.target += fmt.Sprintf(" sequence=%d", m.Sequence)
		return s.mailNotice(615, "")
	}
	remaining := e.Deadline - int32(c.q.now.Unix())
	return textPacket("Zd", fmt.Sprintf("Dungeon time remaining: %d min %d sec.", remaining/60, remaining%60))
}
