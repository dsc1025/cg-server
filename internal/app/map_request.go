package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"math"
	"math/bits"
)

func (s *server) mapRequest(q request) (outcome, []byte) {
	v := s.saves.players[q.entry.ID]
	if v == nil || !q.entry.Owns(v.lock.Key) {
		q.entry.Closing = true
		return handled, nil
	}
	a := &v.login.State
	var fields [6]int32
	for i := range fields {
		fields[i] = protocol.Integer(protocol.Field(q.fields, i+1))
	}
	if fields[0] != a.MapID && fields[1] != a.Floor {
		q.entry.Closing = true
		return handled, nil
	}
	for i, pos := range []int32{a.X, a.Y, a.X, a.Y} {
		if delta := int64(fields[i+2]) - int64(pos); delta < -23 || delta > 23 {
			return handled, nil
		}
	}
	for i := 2; i <= 3; i++ {
		if width := int64(fields[i+2]) - int64(fields[i]); width < 0 || width > 45 {
			return handled, nil
		}
	}
	if s.cfg.data.FindMap(resource.Location{Group: int(fields[0]), Floor: uint32(fields[1])}) == nil {
		return handled, nil
	}
	r, err := s.region(fields)
	if err != nil {
		return failed, nil
	}
	return handled, []byte(r.packet())
}
func (s *server) cellPacket(c game.Cell) (string, error) {
	if c.X == math.MaxInt32 || c.Y == math.MaxInt32 {
		return "", protocol.ErrFrame
	}
	r, err := s.region([6]int32{c.Map, c.Floor, c.X, c.Y, c.X + 1, c.Y + 1})
	if err != nil {
		return "", err
	}
	return r.packet(), nil
}

var mapCRC = func() (table [256]uint16) {
	for i := range table {
		crc := uint16(i) << 8
		for range 8 {
			if crc&0x8000 != 0 {
				crc = crc<<1 ^ 0x1021
			} else {
				crc <<= 1
			}
		}
		table[i] = crc
	}
	return
}()

func layerChecksum(v []uint16) uint16 {
	var crc uint16
	for i := 0; i < 729; i++ {
		var n uint16
		if i < len(v) {
			n = v[i]
		}
		for range 2 {
			crc = crc<<8 ^ mapCRC[crc>>8] ^ uint16(bits.Reverse8(byte(n)))
			n >>= 8
		}
	}
	return crc
}
func (s *server) projected(c game.Cell, x, y int32) (string, error) {
	dx, dy := int64(x)-int64(c.X), int64(y)-int64(c.Y)
	if dx < -12 || dx > 12 || dy < -12 || dy > 12 || dx == 0 && dy == 0 {
		return "", nil
	}
	if c.X < math.MinInt32+25 || c.X > math.MaxInt32-14 || c.Y < math.MinInt32+25 || c.Y > math.MaxInt32-14 {
		return "", protocol.ErrFrame
	}
	if s.cfg.data.FindMap(resource.Location{Group: int(c.Map), Floor: uint32(c.Floor)}) == nil {
		return "", nil
	}
	var out string
	add := func(left, top, right, bottom int64) error {
		r, err := s.readRegion([6]int32{c.Map, c.Floor, int32(left), int32(top), int32(min(math.MaxInt32, right)), int32(min(math.MaxInt32, bottom))}, true)
		if err != nil {
			return err
		}
		if r.bounds[2] == r.bounds[4] && r.bounds[3] == r.bounds[5] {
			return nil
		}
		var fields [9]int32
		copy(fields[:], r.bounds[:])
		for i, v := range r.layers {
			if len(v) > 729 {
				return protocol.ErrFrame
			}
			fields[i+6] = int32(layerChecksum(v))
		}
		out += Numbers("jmb", fields[:]...)
		return nil
	}
	a, b := int64(c.X), int64(c.Y)
	left, top, right, bottom := a-13+min(dx, 0), b-13+min(dy, 0), a+14+max(dx, 0), b+14+max(dy, 0)
	if dx != 0 {
		x0, x1 := left, a-13
		if dx > 0 {
			x0, x1 = a+14, right
		}
		if err := add(x0, top, x1, bottom); err != nil {
			return "", err
		}
	}
	if dy != 0 {
		y0, y1 := top, b-13
		if dy > 0 {
			y0, y1 = b+14, bottom
		}
		if err := add(left, y0, right, y1); err != nil {
			return "", err
		}
	}
	return out, nil
}
