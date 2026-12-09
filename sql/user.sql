INSERT INTO `tbl_user` (`CdKey`, `AccountID`, `AccountPassWord`, `EnableFlg`, `UseFlg`, `TrialFlg`)
SELECT a.id, a.id, a.password_hash, 1, 1, 8
FROM (
  SELECT 'test02' AS id, 'md5:5f00f262789f2818ed02e7d86e31ebf0' AS password_hash
  UNION ALL
  SELECT 'test03', 'md5:40d2de88b3ddd63f1df62f645039e315'
) AS a
WHERE NOT EXISTS (
  SELECT 1 FROM `tbl_user` AS u WHERE u.`CdKey` = a.id OR u.`AccountID` = a.id
);
