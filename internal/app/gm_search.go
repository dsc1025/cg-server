package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/game"
	"slices"
	"strings"
)

func (c *gmCall) boxRate() string {
	args := strings.Fields(c.args)
	const usage = "usage: [boxrate item_id rank party]"
	if len(args) < 3 {
		return c.fail(usage)
	}
	id, valid := gmNumber(args[0])
	rank, ok := gmNumber(args[1])
	party, parsed := gmNumber(args[2])
	if !valid || !ok || !parsed || party < 1 || party > 5 {
		return c.fail(usage)
	}
	c.target = fmt.Sprintf("item=%d rank=%d party=%d", id, rank, party)
	catalog := c.s.cfg.data.Items
	if catalog == nil {
		return c.fail("item unavailable")
	}
	index, ok := catalog.Index[id]
	if !ok || index < 0 || index >= len(catalog.Templates) {
		return c.fail("item unavailable")
	}
	item := &catalog.Templates[index]
	level := item.Fields[11]
	if level > rank {
		return textPacket("Zd", fmt.Sprintf("The Rank is %d Over %d", level, rank))
	}
	if level >= 1 && level <= 30 {
		for i := range 7 {
			group := &catalog.Buckets[i]
			if !slices.Contains(group[level-1], id) {
				continue
			}
			count := 0
			for _, bucket := range group[:min(rank, 30)] {
				count += len(bucket)
			}
			candidates, weight := 4+party, 10
			if i == 4 {
				weight = 1
			}
			rate := float32(candidates) / 10 * float32(weight) / 61 / float32(count)
			return textPacket("Zd", fmt.Sprintf("ID %d (%s) Rank %d. %d/10; TYPE %.3f%%; 1/%d (%.4f%%); FinalRate %.6f%%", id, item.Text[0], level, candidates, float64(weight)*100/61, count, 100/float64(count), rate*100))
		}
	}
	return textPacket("Zd", "Not In Box")
}
func (c *gmCall) searchRow(line string) bool {
	c.s.sendSelection(c.p, []byte(textPacket("Zd", line)))
	return !c.p.entry.Closing
}
func (c *gmCall) boxSearch() string {
	w := c.s.world
	if w == nil {
		return c.fail("world unavailable")
	}
	black, white, all := strings.Contains(c.args, "black"), strings.Contains(c.args, "white"), strings.Contains(c.args, "all")
	heading := "box search "
	switch {
	case all:
		heading = "all " + heading
	case white:
		heading = "white " + heading
	case black:
		heading = "black " + heading
	}
	if !c.searchRow(heading) {
		return c.fail("search output incomplete")
	}
	floor := c.v.login.State.Floor
	global := black || white || all
	shown := 0
	for _, h := range w.GroundObjects() {
		obj, ok := w.Objects.Get(h)
		if !ok || obj.Fields[0] != 2 || !global && obj.Fields[5] != floor {
			continue
		}
		item := w.GroundItem(h)
		if item == nil || item.Fields[3] != 27 || black && item.Fields[0] != 18004 || white && item.Fields[0] != 18003 {
			continue
		}
		at := obj.Cell()
		if !c.s.contains(at) {
			continue
		}
		m := c.s.cfg.data.FindMap(point(at).Location)
		i := int(at.Y)*m.Width + int(at.X)
		if i < 0 || i >= len(m.Tiles) || i >= len(m.Objects) {
			continue
		}
		if !c.searchRow(fmt.Sprintf("(%s)(%d:%d:%d:%d) tile:%d obj:%d", item.Text[0], at.Map, at.Floor, at.X, at.Y, m.Tiles[i], m.Objects[i])) {
			return c.fail("search output incomplete")
		}
		shown++
	}
	c.target = fmt.Sprintf("floor=%d global=%t shown=%d", floor, global, shown)
	return textPacket("Zd", fmt.Sprintf("Find Num = %d", shown))
}

func (c *gmCall) npcSearch() string {
	a := &c.v.login.State
	c.target = fmt.Sprintf("group=%d floor=%d", a.MapID, a.Floor)
	if c.args != "" {
		return c.fail("unexpected arguments")
	}
	warp := c.name == "warpsearch"
	heading, label := "npc search ", "NPCs"
	if warp {
		heading, label = "warp search ", "warps"
	}
	if !c.searchRow(heading) {
		return c.fail("search output incomplete")
	}
	shown := 0
	c.s.world.VisitFloorNPCs(a.MapID, a.Floor, func(n *game.NPC) bool {
		b := &n.State
		if (b.WhichType == 7) != warp || b.WhichType >= 1 && b.WhichType <= 3 {
			return true
		}
		if !c.searchRow(fmt.Sprintf("(%s)(%d:%d:%d:%d)", b.Name, b.MapID, b.Floor, b.X, b.Y)) {
			return false
		}
		shown++
		return true
	})
	c.target += fmt.Sprintf(" shown=%d", shown)
	if c.p.entry.Closing {
		return c.fail("search output incomplete")
	}
	return textPacket("Zd", fmt.Sprintf("%d %s found.", shown, label))
}
