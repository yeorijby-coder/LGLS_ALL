/* =====================================================================
   ECS_OPTION - 모든 Client 가 같이 쓰는 설정 표
   대상 DB : LGLS_MCS_IO  (SQL Server 2008 이상)

   - 여러 번 실행해도 된다. 이미 있는 표와 값은 건드리지 않는다.
   - 새 Client 를 배포하기 전에 먼저 실행한다.
     표가 없으면 새 Client 는 Ecs.ini 를 보지 않고 코드 기본값을 쓴다.
   - 아래 초기값이 현장 Client 의 Ecs.ini 값과 다르면 실행한 뒤 UPDATE 로 맞춘다.
   - 값을 바꾸면 켜져 있는 Client 에 몇 초 안에 반영된다.
       UPDATE ECS_OPTION SET OPT_VALUE = '3'
        WHERE SECTION = 'MENU' AND OPT_KEY = 'TRACK_NO_DIGITS';
   - 변경 이력 : SELECT * FROM ECS_OPTION_HIS ORDER BY HIS_SEQ DESC;
   ===================================================================== */
USE LGLS_MCS_IO;
GO

IF OBJECT_ID(N'dbo.ECS_OPTION', N'U') IS NULL
    CREATE TABLE dbo.ECS_OPTION
    (
        SECTION    varchar(30)    NOT NULL,
        OPT_KEY    varchar(40)    NOT NULL,
        OPT_VALUE  nvarchar(200)  NOT NULL,
        REMARKS    nvarchar(400)  NULL,
        UPD_USER   nvarchar(128)  NOT NULL CONSTRAINT DF_ECS_OPTION_USER DEFAULT (SUSER_SNAME()),
        UPD_DT     datetime       NOT NULL CONSTRAINT DF_ECS_OPTION_DT   DEFAULT (GETDATE()),
        CONSTRAINT PK_ECS_OPTION PRIMARY KEY (SECTION, OPT_KEY)
    );
GO

IF OBJECT_ID(N'dbo.ECS_OPTION_HIS', N'U') IS NULL
    CREATE TABLE dbo.ECS_OPTION_HIS
    (
        HIS_SEQ    int IDENTITY(1,1) NOT NULL CONSTRAINT PK_ECS_OPTION_HIS PRIMARY KEY,
        ACT_TYP    char(1)        NOT NULL,          -- I 추가 / U 변경 / D 삭제
        SECTION    varchar(30)    NOT NULL,
        OPT_KEY    varchar(40)    NOT NULL,
        OLD_VALUE  nvarchar(200)  NULL,
        NEW_VALUE  nvarchar(200)  NULL,
        UPD_USER   nvarchar(128)  NOT NULL,
        HOST_NM    nvarchar(128)  NULL,
        UPD_DT     datetime       NOT NULL
    );
GO

IF OBJECT_ID(N'dbo.TRG_ECS_OPTION_HIS', N'TR') IS NOT NULL
    DROP TRIGGER dbo.TRG_ECS_OPTION_HIS;
GO

CREATE TRIGGER dbo.TRG_ECS_OPTION_HIS ON dbo.ECS_OPTION
AFTER INSERT, UPDATE, DELETE
AS
BEGIN
    SET NOCOUNT ON;

    INSERT INTO dbo.ECS_OPTION_HIS (ACT_TYP, SECTION, OPT_KEY, OLD_VALUE, NEW_VALUE, UPD_USER, HOST_NM, UPD_DT)
    SELECT CASE WHEN d.OPT_KEY IS NULL THEN 'I' WHEN i.OPT_KEY IS NULL THEN 'D' ELSE 'U' END,
           COALESCE(i.SECTION, d.SECTION), COALESCE(i.OPT_KEY, d.OPT_KEY),
           d.OPT_VALUE, i.OPT_VALUE, SUSER_SNAME(), HOST_NAME(), GETDATE()
      FROM inserted i
      FULL OUTER JOIN deleted d ON d.SECTION = i.SECTION AND d.OPT_KEY = i.OPT_KEY;

    UPDATE o SET UPD_USER = SUSER_SNAME(), UPD_DT = GETDATE()
      FROM dbo.ECS_OPTION o
      JOIN inserted i ON i.SECTION = o.SECTION AND i.OPT_KEY = o.OPT_KEY;
END
GO

/* 초기값 - 없는 항목만 넣는다 */
INSERT INTO dbo.ECS_OPTION (SECTION, OPT_KEY, OPT_VALUE, REMARKS)
SELECT s.SECTION, s.OPT_KEY, s.OPT_VALUE, s.REMARKS
  FROM (
        SELECT 'MENU' AS SECTION, 'DIR_ADDR_CV11' AS OPT_KEY, N'310' AS OPT_VALUE, N'C/V#11 방향 전환 확인창에 보이는 PLC D 워드 주소' AS REMARKS
  UNION ALL SELECT 'MENU',   'DIR_ADDR_CV2',      N'301',     N'C/V#2 방향 전환 확인창에 보이는 PLC D 워드 주소'
  UNION ALL SELECT 'MENU',   'HMIDEL_ASK',        N'1',       N'완료처리 때 설비 데이터 삭제를 묻는 범위. 0 안 물음 / 1 S/C 출고 구간과 RGV 구간 / 2 S/C 입고 구간도'
  UNION ALL SELECT 'MENU',   'HMIDEL_WAIT_SEC',   N'10',      N'삭제 신호가 PLC 에 기록되기를 기다리는 시간(초)'
  UNION ALL SELECT 'SC_ERR', 'ERR_TYP',           N'SC_LGLS', N'크레인 에러 문구를 찾는 EQP_ECD_MST 설비 구분'
  UNION ALL SELECT 'SC_ERR', 'DUAL_CODES',        N'73,74',   N'이중입고 에러코드 (쉼표로 구분)'
  UNION ALL SELECT 'SC_ERR', 'EMPTY_CODES',       N'75',      N'공출고 에러코드 (쉼표로 구분)'
  UNION ALL SELECT 'MENU',   'LOADBIT_GATE',      N'1',       N'크레인, RGV 색과 번호를 차상 화물 비트로 거른다. 1 거름 / 0 끔'
  UNION ALL SELECT 'MENU',   'VEH_DOWN_COLOR',    N'1',       N'DOWN, 수동일 때 색. 1 에러색 / 0 회색'
  UNION ALL SELECT 'MENU',   'VEH_SHOW_ON_ORDER', N'1',       N'크레인 작업번호와 색 표시 시점. 1 지시부터 / 0 화물을 실은 뒤'
  UNION ALL SELECT 'MENU',   'TRACK_NO_DIGITS',   N'2',       N'트랙번호 표시 자리수. 2 뒤 두 자리 / 3 세 자리 / 0 자르지 않음'
  UNION ALL SELECT 'USER',   'VIEW_ONLY_ID',      N'LFC',     N'읽기전용으로 취급할 계정. 빈 값이면 쓰지 않음'
       ) s
 WHERE NOT EXISTS (SELECT 1 FROM dbo.ECS_OPTION o WHERE o.SECTION = s.SECTION AND o.OPT_KEY = s.OPT_KEY);
GO

SELECT SECTION, OPT_KEY, OPT_VALUE, REMARKS, UPD_USER, UPD_DT
  FROM dbo.ECS_OPTION
 ORDER BY SECTION, OPT_KEY;
GO
