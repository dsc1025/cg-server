package resource

import (
	"encoding/binary"
	"errors"
	"slices"
	"strings"
	"unicode"
	"unicode/utf8"
)

var ErrMap = errors.New("invalid LS2MAP")

type Map struct {
	HouseRoom                        int32
	Encounters                       []uint16
	EncounterLevel                   int32
	overrides                        map[int]bool
	SourceFloor, DungeonID, Sequence int32
	ID, Battle                       uint32
	Name                             string
	Width, Height                    int
	BGM                              uint16
	Extension, Tail                  []byte
	Tiles, Objects, Collision        []uint16
}

func mapName(group int, raw []byte) string {
	name, err := Field(raw, UTF8, 64)
	if err == nil && (group == 1 || strings.IndexFunc(name, func(r rune) bool { return utf8.RuneLen(r) >= 3 }) >= 0) {
		return name
	}
	// Some static GBK names such as 医院 are also valid two-byte UTF-8 sequences.
	gbk, gbkErr := Field(raw, CP936, 64)
	if err == nil {
		if gbkErr == nil && strings.IndexFunc(gbk, func(r rune) bool { return unicode.Is(unicode.Han, r) }) >= 0 {
			return gbk
		}
		return name
	}
	if gbkErr == nil {
		return gbk
	}
	name, _ = Field(raw, CP950, 64)
	return name
}

func ParseMap(group int, b []byte) (*Map, error) {
	if len(b) < 44 || string(b[:6]) != "LS2MAP" {
		return nil, ErrMap
	}
	be := binary.BigEndian
	m := &Map{EncounterLevel: -1, SourceFloor: -1, ID: uint32(be.Uint16(b[6:])), Width: int(be.Uint16(b[40:])), Height: int(be.Uint16(b[42:]))}
	if m.Width == 0 || m.Height == 0 {
		return nil, ErrMap
	}
	m.Name = mapName(group, b[8:39])
	b = b[44:]
	layers := 2
	if group == 0 && m.ID == 65535 {
		if len(b) < 14 {
			return nil, ErrMap
		}
		n := int(be.Uint32(b))
		if n < 14 || n > len(b) {
			return nil, ErrMap
		}
		m.Extension = slices.Clone(b[4:n])
		m.ID = be.Uint32(b[4:])
		m.Battle = be.Uint32(b[8:])
		m.BGM = be.Uint16(b[12:])
		b = b[n:]
		layers++
	}
	count := m.Width * m.Height
	if count > len(b)/(layers*2) {
		return nil, ErrMap
	}
	read := func() []uint16 {
		v := make([]uint16, count)
		for i := range v {
			v[i] = be.Uint16(b)
			b = b[2:]
		}
		return v
	}
	m.Tiles = read()
	m.Objects = read()
	if layers == 3 {
		m.Collision = read()
	}
	m.Tail = slices.Clone(b)
	return m, nil
}
