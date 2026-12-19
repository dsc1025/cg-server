package storage

import "github.com/dsc1025/cg-server/internal/character"

func PlayerInteger(s *character.State, index int) any {
	if index < 0 || index >= 263 {
		return nil
	}
	return characterFields(s)[index]
}

// characterFields follows the explicit column order in character_snapshot.c.
func characterFields(s *character.State) [CharacterColumns]any {
	var p [CharacterColumns]any
	p[0] = &s.WhichType
	p[1] = &s.BaseImageNumber
	p[2] = &s.BaseBaseImageNumber
	p[3] = &s.MapID
	p[4] = &s.Floor
	p[5] = &s.X
	p[6] = &s.Y
	p[7] = &s.Dir
	p[8] = &s.Level
	p[9] = &s.HP
	p[10] = &s.ForcePoint
	p[11] = &s.Vital
	p[12] = &s.Str
	p[13] = &s.Tough
	p[14] = &s.Quick
	p[15] = &s.Magic
	p[16] = &s.Luck
	p[17] = &s.Tribe
	p[18] = &s.AttribEarth
	p[19] = &s.AttribWater
	p[20] = &s.AttribFire
	p[21] = &s.AttribWind
	p[22] = &s.Poison
	p[23] = &s.Sleep
	p[24] = &s.Stone
	p[25] = &s.Drunk
	p[26] = &s.Confusion
	p[27] = &s.Amnesia
	p[28] = &s.Critical
	p[29] = &s.Counter
	p[30] = &s.HitRate
	p[31] = &s.Avoid
	p[32] = &s.ItemLimit
	p[33] = &s.HaveSkillLimit
	p[34] = &s.DeadCount
	p[35] = &s.DamageCount
	p[36] = &s.KillPetCount
	p[37] = &s.LastTimeSetLuck
	p[38] = &s.Injury
	p[39] = &s.WalkInterval
	p[40] = &s.LoopInterval
	p[41] = &s.Exp
	p[42] = &s.LevelUpPoint
	p[43] = &s.ImageType
	p[44] = &s.NameColor
	p[45] = &s.AllocPoint
	p[46] = &s.EatTime
	p[47] = &s.ThankFlower
	p[48] = &s.DataPlaceNumber
	p[49] = &s.Registration
	p[50] = &s.MainJob
	p[51] = &s.JobRank
	p[52] = &s.JobAncestry
	p[53] = &s.FaceImageNumber
	p[54] = &s.Gold
	p[55] = &s.Crystal
	p[56] = &s.PoolGold
	p[57] = &s.Power
	p[58] = &s.Dex
	p[59] = &s.Intelligence
	p[60] = &s.Charm
	p[61] = &s.Fame
	p[62] = &s.IndexOfEqTitle
	p[63] = &s.SavePoint
	p[64] = &s.DefaultPet
	p[65] = &s.ChatVolume
	p[66] = &s.HelpPoint
	p[67] = &s.LoginCount
	p[68] = &s.TalkCount
	p[69] = &s.GetPetCount
	p[70] = &s.SendMailCount
	p[71] = &s.MergeItemCount
	p[72] = &s.WalkCount
	p[73] = &s.DeadPetCount
	p[74] = &s.ResurrectPetCount
	p[75] = &s.HealPetCount
	p[76] = &s.CaptureCount
	p[77] = &s.OtherFlags
	p[78] = &s.FameGetValue
	p[79] = &s.FameGetTime
	p[80] = &s.FameAutoDownTime
	p[81] = &s.SickLevel
	p[82] = &s.RenewalFlags
	for i := range s.EndEvents {
		p[83+i] = &s.EndEvents[i]
	}
	for i := range s.CurrentEvents {
		p[115+i] = &s.CurrentEvents[i]
	}
	for i := range s.Recipes {
		p[147+i] = &s.Recipes[i]
	}
	for i := range s.Album {
		p[211+i] = &s.Album[i]
	}
	p[243] = &s.MaxPoolPetHaveLimit
	p[244] = &s.MaxPoolItemHaveLimit
	p[245] = &s.DuelPoint
	p[246] = &s.PopupNameColor
	p[247] = &s.Position
	p[248] = &s.Debugger
	for i := range s.DungeonClears {
		p[249+i] = &s.DungeonClears[i]
	}
	p[252] = &s.LastSaveTime
	p[253] = &s.RankDownFlags
	p[254] = &s.Penalty
	p[255] = &s.LoginPoint
	p[256] = &s.FeverResetTime
	p[257] = &s.FeverHaveTime
	p[258] = &s.HouseID
	p[259] = &s.HouseLimit
	p[260] = &s.TimeOutDungeonID
	p[261] = &s.TimeOutServerNumber
	p[262] = &s.OriginalImageNumber
	p[263] = &s.Name
	p[264] = &s.OwnTitle
	p[265] = &s.CDKey
	p[266] = &s.DataFlags1
	for i := range s.PetSequences {
		p[267+i] = &s.PetSequences[i]
	}
	for i := range s.Titles {
		pos := 272 + 2*i
		if i >= 24 {
			pos = 343 + 2*(i-24)
		}
		p[pos] = &s.Titles[i]
		p[pos+1] = &s.TitleMakerIDs[i]
	}
	p[320] = &s.GuildID
	p[321] = &s.TitleID
	p[322] = &s.Sequence
	p[326] = &s.SortType
	for i := range s.MonsterCloseness {
		p[323+i] = &s.MonsterCloseness[i]
	}
	for i := range s.GlobalFlags {
		p[327+i] = &s.GlobalFlags[i]
	}
	for i := range s.TimedFlags {
		p[423+i] = &s.TimedFlags[i]
	}
	return p
}
