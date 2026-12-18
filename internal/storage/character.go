package storage

import (
	"fmt"
	"strconv"
	"unicode/utf8"

	"github.com/dsc1025/cg-server/internal/character"
)

const CharacterColumns = 431

type Cell struct {
	Text  string
	Valid bool
}

type CharacterRow [CharacterColumns]Cell

func shortText(s string) string {
	const maxBytes = 31
	n := 0
	for n < len(s) && n < maxBytes && s[n] != 0 {
		r, size := utf8.DecodeRuneInString(s[n:])
		if (r == utf8.RuneError && size == 1) || n+size > maxBytes {
			break
		}
		n += size
	}
	return s[:n]
}

func (row *CharacterRow) Decode() (character.State, error) {
	var s character.State
	for i, field := range characterFields(&s) {
		cell := row[i]
		if !cell.Valid {
			continue
		}
		if p, ok := field.(*string); ok {
			*p = shortText(cell.Text)
			continue
		}
		bits := 32
		if _, ok := field.(*int8); ok {
			bits = 8
		}
		v, err := strconv.ParseInt(cell.Text, 10, bits)
		if err != nil {
			return character.State{}, fmt.Errorf("character column %d: %w", i, err.(*strconv.NumError).Err)
		}
		switch p := field.(type) {
		case *int32:
			*p = int32(v)
		case *int8:
			*p = int8(v)
		case *uint32:
			*p = uint32(v)
		default:
			return character.State{}, fmt.Errorf("unmapped character column %d", i)
		}
	}
	return s, nil
}

// Merge preserves the original cell when its runtime projection is unchanged.
func (row CharacterRow) Merge(next character.State) (CharacterRow, error) {
	old, err := row.Decode()
	if err != nil {
		return CharacterRow{}, err
	}
	before := characterFields(&old)
	for i, field := range characterFields(&next) {
		var value string
		switch p := field.(type) {
		case *string:
			if *p == *before[i].(*string) {
				continue
			}
			if shortText(*p) != *p {
				return CharacterRow{}, fmt.Errorf("invalid character text at column %d", i)
			}
			value = *p
		case *int32:
			if *p == *before[i].(*int32) {
				continue
			}
			value = strconv.FormatInt(int64(*p), 10)
		case *int8:
			if *p == *before[i].(*int8) {
				continue
			}
			value = strconv.FormatInt(int64(*p), 10)
		case *uint32:
			if *p == *before[i].(*uint32) {
				continue
			}
			value = strconv.FormatInt(int64(int32(*p)), 10)
		default:
			return CharacterRow{}, fmt.Errorf("unmapped character column %d", i)
		}
		row[i] = Cell{Text: value, Valid: true}
	}
	return row, nil
}
