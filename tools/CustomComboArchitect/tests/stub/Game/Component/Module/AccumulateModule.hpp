#pragma once
namespace MODULETYPE { enum VALUE { ACCUMULATE = 1 }; }
struct IModule {};
struct CAccumulateModule : IModule { int m_nStepZero = 0, m_nDrawOff = 0; void SetStepZero() { ++m_nStepZero; } void SetDrawOff() { ++m_nDrawOff; } };
