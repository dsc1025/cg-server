package resource

import (
	"strconv"
	"strings"
)

type Tiles map[uint16][19]int32

func decimal(s string) int32 {
	s = strings.TrimLeft(s, " \r\t\n\v\f")
	i := 0
	if len(s) > 0 && (s[0] == '+' || s[0] == '-') {
		i++
	}
	for i < len(s) && s[i] >= '0' && s[i] <= '9' {
		i++
	}
	n, _ := strconv.ParseInt(s[:i], 10, 64)
	return int32(n)
}
func lines(data string, yield func(string)) {
	for len(data) > 0 {
		line, rest, _ := strings.Cut(data, "\n")
		data = rest
		if i := strings.IndexAny(line, "\x00\r"); i >= 0 {
			line = line[:i]
		}
		yield(line)
	}
}
func normalize(s string) string {
	var b strings.Builder
	var last byte
	for i := 0; i < len(s); i++ {
		c := s[i]
		if c == last {
			continue
		}
		b.WriteByte(c)
		last = 0
		if c == 92 && i+1 < len(s) {
			i++
			b.WriteByte(s[i])
		} else if c == ' ' || c == '\t' {
			last = c
		}
	}
	s = b.String()
	if len(s) > 0 && (s[0] == ' ' || s[0] == '\t') {
		s = s[1:]
	}
	return s
}
func ParseTiles(raw string) Tiles {
	t := make(Tiles)
	lines(raw, func(line string) {
		line = normalize(line)
		if strings.HasPrefix(line, "#") {
			return
		}
		f := strings.Split(line, " ")
		num := func(v string) int32 { return decimal(v[:min(63, len(v))]) }
		id := num(f[0])
		if id >= 220000 {
			id -= 200000
		} else if id >= 20000 {
			return
		}
		if id < 0 || id >= 65535 {
			return
		}
		row := [19]int32{2: 1}
		for i, v := range f[1:min(20, len(f))] {
			row[i] = num(v)
		}
		t[uint16(id)] = row
	})
	return t
}
func (m *Map) ValidateTiles(t Tiles) bool {
	if m.Extension != nil {
		return true
	}
	for _, layer := range [][]uint16{m.Tiles, m.Objects} {
		if len(layer) != m.Width*m.Height {
			return false
		}
		for _, id := range layer {
			if _, ok := t[id]; !ok || id == 65535 {
				return false
			}
		}
	}
	return true
}
func (m *Map) SetWalkable(x, y, value int) bool {
	// The original setter accepts the outer edge and indexes by linear offset.
	if x < 0 || y < 0 || x > m.Width || y > m.Height {
		return false
	}
	if m.overrides == nil {
		m.overrides = make(map[int]bool)
	}
	cell := y*m.Width + x
	if value == 1 || value == -1 {
		m.overrides[cell] = value == 1
	} else {
		delete(m.overrides, cell)
	}
	return true
}
func (m *Map) Walkable(t Tiles, x, y, override int) bool {
	if m == nil || x < 0 || y < 0 || x >= m.Width || y >= m.Height {
		return false
	}
	i := y*m.Width + x
	if override != -1 {
		return override > 0
	}
	if result, ok := m.overrides[i]; ok {
		return result
	}
	if m.Extension != nil {
		return m.Collision == nil || i < len(m.Collision) && m.Collision[i]&0x100 == 0
	}
	if i >= len(m.Objects) || i >= len(m.Tiles) {
		return false
	}
	v := t[m.Objects[i]][2]
	return v == 2 || v == 1 && m.Tiles[i] != 0 && t[m.Tiles[i]][2] == 1
}
func (m *Map) Step(t Tiles, x, y, dir int) bool {
	d := [8][2]int{{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}}[dir&7]
	a, b := x+d[0], y+d[1]
	return m.Walkable(t, a, b, -1) && (a == x || b == y || m.Walkable(t, a, y, -1) && m.Walkable(t, x, b, -1))
}
func (m *Map) Information(x, y int, raw uint16) uint16 {
	if m.overrides == nil {
		return raw
	}
	if m.overrides[y*m.Width+x] {
		return raw &^ 0x100
	}
	return raw | 0xc100
}
func (d *Data) BattleResources(tile uint16) [3]int32 {
	fields := d.tiles[tile]
	return [3]int32(fields[8:11])
}

func (m *Map) DuelScene(t Tiles, x, y int, random func(int, int) int) (uint32, bool) {
	if m == nil || x < 0 || y < 0 || x >= m.Width || y >= m.Height || y*m.Width+x >= len(m.Tiles) {
		return ^uint32(0), true
	}
	if random == nil {
		return 0, false
	}
	i := random(0, 2)
	if i < 0 || i > 2 {
		return 0, false
	}
	return uint32(t[m.Tiles[y*m.Width+x]][8+i]), true
}
