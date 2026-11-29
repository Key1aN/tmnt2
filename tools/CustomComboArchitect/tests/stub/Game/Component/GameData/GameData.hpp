#pragma once
struct CSecretStub { int a = 0, d = 0, ae = 0, c = 0;
  int32 GetAttackLevel() const { return a; } int32 GetDefenceLevel() const { return d; }
  int32 GetAerialLevel() const { return ae; } int32 GetChargeLevel() const { return c; } };
struct CRecordStub { CSecretStub m_secret; CSecretStub& Secret() { return m_secret; } };
struct CGameData { static CRecordStub s_rec; static CRecordStub& Record() { return s_rec; } };
