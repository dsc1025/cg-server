package record

import (
	"math"
	"strings"
)

type Cursor struct {
	rest string
	done bool
}

func NewCursor(s string) Cursor            { return Cursor{rest: cstring(s)} }
func (c Cursor) Remaining() (string, bool) { return c.rest, !c.done }

func digits(s string, wrap bool) (int32, string, bool) {
	i := 0
	negative := strings.HasPrefix(s, "-")
	if negative && wrap || strings.HasPrefix(s, "+") {
		i++
	}
	start := i
	var v uint32
	for i < len(s) && s[i] >= '0' && s[i] <= '9' {
		d := uint32(s[i] - '0')
		if !wrap && v > (math.MaxInt32-d)/10 {
			return 0, s, false
		}
		v = v*10 + d
		i++
	}
	if i == start {
		return 0, s, false
	}
	if negative {
		v = 0 - v
	}
	return int32(v), s[i:], true
}
func (c *Cursor) Event() (int32, bool) {
	v, r, ok := digits(c.rest, true)
	if ok {
		c.rest = r
	}
	return v, ok
}
func (c *Cursor) Shop() (int32, bool) {
	v, r, ok := digits(c.rest, false)
	if ok {
		c.rest = r
	}
	return v, ok
}
func (c *Cursor) GM(sequence bool) (int32, bool) {
	s := strings.TrimLeft(c.rest, " ")
	if sequence && (s == "-1" || strings.HasPrefix(s, "-1 ")) {
		c.rest = s[2:]
		return -1, true
	}
	v, r, ok := digits(s, false)
	if !ok || r != "" && r[0] != ' ' {
		return 0, false
	}
	c.rest = r
	return v, true
}
func (c *Cursor) Trade(capacity int) (int32, bool) {
	if c.done || capacity <= 0 {
		return 0, false
	}
	field, r, found := strings.Cut(c.rest, "|")
	c.rest = r
	c.done = !found
	v, _, _ := digits(strings.TrimLeft(field[:min(len(field), capacity-1)], " \t\r\n\v\f"), true)
	return v, true
}
