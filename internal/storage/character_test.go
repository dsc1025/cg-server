package storage

import (
	"strconv"
	"strings"
	"testing"
)

func TestCharacterColumns(t *testing.T) {
	var row, blank CharacterRow
	for i := range row {
		row[i] = Cell{strconv.Itoa(i + 1), true}
	}
	row[248], row[253] = Cell{"-128", true}, Cell{"127", true}
	row[266] = Cell{"-1", true}
	s, err := row.Decode()
	if err != nil || s.DataFlags1 != ^uint32(0) || s.Titles[24] != 344 || s.TitleMakerIDs[63] != 423 {
		t.Fatal("bad projection", err)
	}
	if got, err := blank.Merge(s); err != nil || got != row {
		t.Fatal("column mismatch", err)
	}
	row[248].Text = "128"
	if _, err := row.Decode(); err == nil {
		t.Fatal("tinyint overflow")
	}
}

func TestRetainedCells(t *testing.T) {
	var row CharacterRow
	row[263] = Cell{strings.Repeat("角", 11), true}
	row[264] = Cell{"", true}
	s, err := row.Decode()
	if err != nil || len(s.Name) != 30 {
		t.Fatal("split UTF-8", err)
	}
	s.HP = 5
	got, err := row.Merge(s)
	row[9] = Cell{"5", true}
	if err != nil || got != row {
		t.Fatal("unrelated cell changed", err)
	}
}
