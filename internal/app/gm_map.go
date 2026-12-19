package app

import (
	"fmt"
	"strconv"
	"strings"

	"github.com/dsc1025/cg-server/internal/game"
)

func (c *gmCall) morph() string {
	end := 0
	if strings.HasPrefix(c.args, "+") || strings.HasPrefix(c.args, "-") {
		end++
	}
	for end < len(c.args) && c.args[end] >= '0' && c.args[end] <= '9' {
		end++
	}
	n, _ := strconv.ParseInt(c.args[:end], 10, 64)
	if n < 0 || n > 2 {
		n = 3
	}
	c.s.morphMode = int32(n)
	c.target = fmt.Sprintf("morph_mode=%d", n)
	c.result = "mode set"
	return c.s.mailNotice(1827+int32(n), "")
}

func (c *gmCall) metamo() string {
	image, ok := gmNumber(c.args)
	if !ok {
		return c.fail("invalid image number")
	}
	s, l := c.s, &c.v.login
	if s.cfg.data == nil || s.cfg.data.Skills == nil || s.cfg.data.Crafting == nil {
		return c.fail("appearance calculation unavailable")
	}
	a := &l.State
	c.target += fmt.Sprintf(" original_image=%d->%d", a.OriginalImageNumber, image)
	a.BaseImageNumber, a.BaseBaseImageNumber, a.OriginalImageNumber = image, image, image
	if l.RecalculateOwner(s.cfg.data, s.cfg.primary) != nil {
		return c.fail("image updated but recalculation failed")
	}
	record, err := s.playerRecord(c.v)
	if err != nil {
		return c.fail("image updated but broadcast failed")
	}
	s.nearbyPacket(c.p.recipient, nil, textPacket("nsY", record))
	return textPacket("Zd", "GM command completed.")
}

func gmMapFields(args string, dst []int32) bool {
	fields := strings.Fields(args)
	if len(fields) != len(dst) {
		return false
	}
	for i, token := range fields {
		n, err := strconv.ParseInt(token, 10, 32)
		if err != nil {
			return false
		}
		dst[i] = int32(n)
	}
	return true
}

func (c *gmCall) mapEffect() string {
	var f [3]int32
	clearAll := 0
	if c.args == "alloff" {
		clearAll = 1
	} else if !gmMapFields(c.args, f[:]) {
		return c.fail("invalid effect arguments")
	}
	packet := []byte(mapEffect(f[1], f[2]))
	sent, failed := 0, 0
	s := c.s
	for _, slot := range s.slots {
		p := s.links[slot]
		v := s.observer(p)
		if v == nil || clearAll == 1 && v.effectMask == 0 || clearAll == 0 && v.login.State.Floor != f[0] {
			continue
		}
		s.sendSelection(p, packet)
		if p.entry.Closing {
			failed++
			continue
		}
		sent++
		if clearAll == 1 {
			v.effectMask = 0
		} else if f[2] != 0 {
			v.effectMask |= uint32(f[1])
		} else {
			v.effectMask &^= uint32(f[1])
		}
	}
	c.target = fmt.Sprintf("alloff=%d floor=%d mask=%d enabled=%d sent=%d failed=%d", clearAll, f[0], f[1], f[2], sent, failed)
	if failed != 0 {
		return c.fail("effect delivery incomplete")
	}
	return textPacket("Zd", "GM command completed.")
}

func (c *gmCall) setObject() string {
	const invalid = "invalid map cell or object"
	var f [5]int32
	c.target = fmt.Sprintf("map cell=%.120s", c.args)
	if !gmMapFields(c.args, f[:]) || uint32(f[0]) >= 6 || f[1] < 0 || f[4] < -1 || f[4] > 65535 {
		return c.fail(invalid)
	}
	at := game.Cell{Map: f[0], Floor: f[1], X: f[2], Y: f[3]}
	s := c.s
	if !s.contains(at) {
		return c.fail(invalid)
	}
	m := s.cfg.data.FindMap(point(at).Location)
	i := int(at.Y)*m.Width + int(at.X)
	if i < 0 || i >= len(m.Objects) {
		return c.fail(invalid)
	}
	if f[4] != -1 {
		m.Objects[i] = uint16(f[4])
	}
	failed := false
	packet, err := s.cellPacket(at)
	for _, slot := range s.slots {
		p := s.links[slot]
		if s.observer(p) == nil {
			continue
		}
		pos := cell(p)
		dx, dy := int64(at.X)-int64(pos.X), int64(at.Y)-int64(pos.Y)
		if pos.Map != at.Map || pos.Floor != at.Floor || dx < -13 || dx > 13 || dy < -13 || dy > 13 {
			continue
		}
		if err != nil {
			failed = true
			continue
		}
		s.sendSelection(p, []byte(packet))
		failed = failed || p.entry.Closing
	}
	if failed {
		return c.fail("cell updated, client refresh incomplete")
	}
	return textPacket("Zd", "GM command completed.")
}

func (c *gmCall) battleMap() string {
	if c.args != "" {
		return c.fail("unexpected arguments")
	}
	at := cell(c.p)
	c.target += fmt.Sprintf(" position=%d/%d/%d/%d", at.Map, at.Floor, at.X, at.Y)
	d := c.s.cfg.data
	m := d.FindMap(point(at).Location)
	if !c.s.contains(at) {
		return c.fail("map cell unavailable")
	}
	i := int(at.Y)*m.Width + int(at.X)
	if i < 0 || i >= len(m.Objects) || i >= len(m.Tiles) {
		return c.fail("map cell unavailable")
	}
	r := d.BattleResources(m.Tiles[i])
	return textPacket("Zd", fmt.Sprintf("obj(%d) tile(%d) %d %d %d", m.Objects[i], m.Tiles[i], r[0], r[1], r[2]))
}
