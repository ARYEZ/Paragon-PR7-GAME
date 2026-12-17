#include "UI/PWHUDArt.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"

namespace
{
	// ---- Shapes, as signed distances (negative inside). Coordinates: x right, y down, the button is -1..1. ----
	struct FShape
	{
		enum EKind { Circle, Ring, Seg, Poly, Arc } Kind = Circle;
		bool bCut = false;      // carve out of what is there instead of adding
		FVector2f A = FVector2f::ZeroVector, B = FVector2f::ZeroVector;
		float R = 0.f, T = 0.f; // radius, half thickness
		float A0 = 0.f, A1 = 0.f;
		TArray<FVector2f> Points;
	};

	float SegDistance(const FVector2f& P, const FVector2f& A, const FVector2f& B)
	{
		const FVector2f E = B - A, W = P - A;
		const float Len2 = FMath::Max(FVector2f::DotProduct(E, E), 1e-6f);
		return (W - E * FMath::Clamp(FVector2f::DotProduct(W, E) / Len2, 0.f, 1.f)).Size();
	}

	float PolyDistance(const FVector2f& P, const TArray<FVector2f>& V)
	{
		const int32 N = V.Num();
		if (N < 3) { return 1e3f; }
		float D = FVector2f::DotProduct(P - V[0], P - V[0]);
		float S = 1.f;
		for (int32 i = 0, j = N - 1; i < N; j = i, ++i)
		{
			const FVector2f E = V[j] - V[i], W = P - V[i];
			const FVector2f Bv = W - E * FMath::Clamp(FVector2f::DotProduct(W, E) / FMath::Max(FVector2f::DotProduct(E, E), 1e-6f), 0.f, 1.f);
			D = FMath::Min(D, FVector2f::DotProduct(Bv, Bv));
			const bool C1 = P.Y >= V[i].Y, C2 = P.Y < V[j].Y, C3 = E.X * W.Y > E.Y * W.X;
			if ((C1 && C2 && C3) || (!C1 && !C2 && !C3)) { S = -S; }
		}
		return S * FMath::Sqrt(D);
	}

	FVector2f OnCircle(const FVector2f& C, float R, float Degrees)
	{
		const float Rad = FMath::DegreesToRadians(Degrees);
		return C + FVector2f(FMath::Cos(Rad), FMath::Sin(Rad)) * R;
	}

	float ShapeDistance(const FShape& S, const FVector2f& P)
	{
		switch (S.Kind)
		{
		case FShape::Circle: return (P - S.A).Size() - S.R;
		case FShape::Ring:   return FMath::Abs((P - S.A).Size() - S.R) - S.T;
		case FShape::Seg:    return SegDistance(P, S.A, S.B) - S.T;
		case FShape::Poly:   return PolyDistance(P, S.Points);
		default:
		{
			// An arc from A0 to A1 degrees (0 = right, 90 = down).
			const FVector2f Rel = P - S.A;
			float Angle = FMath::RadiansToDegrees(FMath::Atan2(Rel.Y, Rel.X));
			while (Angle < S.A0) { Angle += 360.f; }
			while (Angle >= S.A0 + 360.f) { Angle -= 360.f; }
			if (Angle <= S.A1) { return FMath::Abs(Rel.Size() - S.R) - S.T; }
			return FMath::Min((P - OnCircle(S.A, S.R, S.A0)).Size(), (P - OnCircle(S.A, S.R, S.A1)).Size()) - S.T;
		}
		}
	}

	struct FGlyph
	{
		TArray<FShape> Shapes;

		FGlyph& Circle(float X, float Y, float R, bool bCut = false) { FShape S; S.Kind = FShape::Circle; S.A = FVector2f(X, Y); S.R = R; S.bCut = bCut; Shapes.Add(S); return *this; }
		FGlyph& Ring(float X, float Y, float R, float T) { FShape S; S.Kind = FShape::Ring; S.A = FVector2f(X, Y); S.R = R; S.T = T; Shapes.Add(S); return *this; }
		FGlyph& Seg(float X0, float Y0, float X1, float Y1, float T, bool bCut = false) { FShape S; S.Kind = FShape::Seg; S.A = FVector2f(X0, Y0); S.B = FVector2f(X1, Y1); S.T = T; S.bCut = bCut; Shapes.Add(S); return *this; }
		FGlyph& Arc(float X, float Y, float R, float A0, float A1, float T) { FShape S; S.Kind = FShape::Arc; S.A = FVector2f(X, Y); S.R = R; S.A0 = A0; S.A1 = A1; S.T = T; Shapes.Add(S); return *this; }
		FGlyph& Poly(std::initializer_list<float> XY, bool bCut = false)
		{
			FShape S; S.Kind = FShape::Poly; S.bCut = bCut;
			for (const float* It = XY.begin(); It + 1 < XY.end(); It += 2) { S.Points.Add(FVector2f(It[0], It[1])); }
			Shapes.Add(S);
			return *this;
		}

		float Distance(const FVector2f& P) const
		{
			float D = 1e3f;
			for (const FShape& S : Shapes)
			{
				const float SD = ShapeDistance(S, P);
				D = S.bCut ? FMath::Max(D, -SD) : FMath::Min(D, SD);
			}
			return D;
		}
	};

	const float FlameXY[] = { 0.f, -0.64f, 0.26f, -0.2f, 0.42f, 0.16f, 0.32f, 0.46f, 0.f, 0.62f, -0.32f, 0.46f, -0.42f, 0.16f, -0.22f, -0.06f, -0.14f, -0.32f };

	FGlyph& Flame(FGlyph& G, float Scale, float OffsetY)
	{
		FShape S; S.Kind = FShape::Poly;
		for (int32 i = 0; i + 1 < UE_ARRAY_COUNT(FlameXY); i += 2) { S.Points.Add(FVector2f(FlameXY[i] * Scale, FlameXY[i + 1] * Scale + OffsetY)); }
		G.Shapes.Add(S);
		return G;
	}

	const TMap<FString, FGlyph>& Glyphs()
	{
		static TMap<FString, FGlyph> Map;
		if (Map.Num() > 0) { return Map; }

		// ---- Powers, by short name ----
		Map.Add(TEXT("Bolt")).Poly({ 0.2f, -0.66f, -0.38f, 0.1f, -0.04f, 0.1f, -0.22f, 0.66f, 0.4f, -0.14f, 0.06f, -0.14f });
		Map.Add(TEXT("Lance")).Seg(-0.52f, 0.52f, 0.2f, -0.2f, 0.07f).Poly({ 0.64f, -0.64f, 0.08f, -0.4f, 0.4f, -0.08f }).Seg(-0.4f, 0.12f, -0.12f, 0.4f, 0.055f);
		{
			FGlyph& G = Map.Add(TEXT("Burst"));
			G.Circle(0.f, 0.f, 0.2f);
			for (int32 i = 0; i < 8; ++i)
			{
				const FVector2f A = OnCircle(FVector2f::ZeroVector, 0.34f, i * 45.f), B = OnCircle(FVector2f::ZeroVector, i % 2 == 0 ? 0.66f : 0.54f, i * 45.f);
				G.Seg(A.X, A.Y, B.X, B.Y, 0.055f);
			}
		}
		{
			FGlyph& G = Map.Add(TEXT("Port"));
			G.Circle(0.f, 0.f, 0.15f);
			for (int32 i = 0; i < 4; ++i) { G.Arc(0.f, 0.f, 0.36f, i * 90.f + 10.f, i * 90.f + 60.f, 0.05f); }
			for (int32 i = 0; i < 6; ++i) { G.Arc(0.f, 0.f, 0.6f, i * 60.f + 35.f, i * 60.f + 65.f, 0.04f); }
		}
		Map.Add(TEXT("Dart")).Poly({ 0.66f, -0.66f, 0.3f, 0.04f, 0.1f, -0.1f, -0.04f, -0.3f }).Seg(0.08f, -0.08f, -0.3f, 0.3f, 0.07f).Seg(-0.24f, 0.56f, -0.58f, 0.62f, 0.045f).Seg(-0.56f, 0.24f, -0.62f, 0.58f, 0.045f).Circle(-0.44f, 0.44f, 0.1f);
		Map.Add(TEXT("Sear")).Seg(-0.6f, 0.3f, 0.6f, -0.3f, 0.11f).Seg(-0.6f, -0.02f, 0.34f, -0.49f, 0.035f).Seg(-0.34f, 0.49f, 0.6f, 0.02f, 0.035f);
		Flame(Map.Add(TEXT("Flash")), 0.8f, -0.14f).Arc(0.f, 0.1f, 0.62f, 25.f, 155.f, 0.05f);
		// (the Arclight set)
		Map.Add(TEXT("Arc")).Circle(0.34f, -0.34f, 0.24f).Poly({ 0.2f, -0.56f, 0.56f, -0.2f, -0.62f, 0.62f }).Seg(-0.56f, 0.1f, -0.24f, -0.22f, 0.045f).Seg(-0.1f, 0.56f, 0.22f, 0.24f, 0.045f);
		Map.Add(TEXT("Cannon")).Circle(0.28f, 0.f, 0.34f).Poly({ 0.28f, -0.32f, 0.28f, 0.32f, -0.66f, 0.f }).Arc(0.2f, 0.f, 0.52f, -62.f, 62.f, 0.05f);
		{
			FGlyph& G = Map.Add(TEXT("Star"));
			G.Poly({ 0.f, -0.5f, 0.13f, -0.13f, 0.5f, 0.f, 0.13f, 0.13f, 0.f, 0.5f, -0.13f, 0.13f, -0.5f, 0.f, -0.13f, -0.13f });
			for (int32 i = 0; i < 4; ++i) { G.Arc(0.f, 0.f, 0.6f, i * 90.f + 22.f, i * 90.f + 68.f, 0.055f); }
		}
		Map.Add(TEXT("Wave")).Poly({ -0.66f, 0.f, -0.24f, -0.24f, -0.24f, 0.24f }).Arc(-0.66f, 0.f, 0.64f, -36.f, 36.f, 0.06f).Arc(-0.66f, 0.f, 0.92f, -36.f, 36.f, 0.06f).Arc(-0.66f, 0.f, 1.2f, -34.f, 34.f, 0.06f);
		Map.Add(TEXT("Long")).Seg(-0.64f, 0.f, 0.1f, 0.f, 0.07f).Ring(0.3f, 0.f, 0.3f, 0.05f).Circle(0.3f, 0.f, 0.1f).Seg(0.3f, -0.5f, 0.3f, -0.28f, 0.045f).Seg(0.3f, 0.28f, 0.3f, 0.5f, 0.045f).Seg(0.56f, 0.f, 0.72f, 0.f, 0.045f);
		{
			FGlyph& G = Map.Add(TEXT("Dawn"));
			G.Circle(0.f, 0.f, 0.26f);
			for (int32 i = 0; i < 12; ++i)
			{
				const float Wide = i % 3 == 0 ? 0.08f : 0.05f;
				const FVector2f A = OnCircle(FVector2f::ZeroVector, 0.38f, i * 30.f), B = OnCircle(FVector2f::ZeroVector, i % 3 == 0 ? 0.68f : 0.52f, i * 30.f);
				G.Seg(A.X, A.Y, B.X, B.Y, Wide * 0.8f);
			}
		}
		Map.Add(TEXT("Fly")).Seg(-0.46f, -0.02f, 0.f, -0.46f, 0.08f).Seg(0.f, -0.46f, 0.46f, -0.02f, 0.08f).Seg(-0.46f, 0.42f, 0.f, -0.02f, 0.08f).Seg(0.f, -0.02f, 0.46f, 0.42f, 0.08f);
		Map.Add(TEXT("Jump")).Poly({ 0.f, -0.66f, -0.4f, -0.12f, 0.4f, -0.12f }).Seg(0.f, -0.12f, 0.f, 0.24f, 0.12f).Seg(-0.46f, 0.58f, 0.46f, 0.58f, 0.055f);
		Map.Add(TEXT("Speed")).Poly({ 0.66f, 0.f, 0.14f, -0.42f, 0.14f, 0.42f }).Seg(-0.6f, -0.26f, 0.02f, -0.26f, 0.055f).Seg(-0.4f, 0.f, 0.02f, 0.f, 0.055f).Seg(-0.6f, 0.26f, 0.02f, 0.26f, 0.055f);
		Map.Add(TEXT("Slam")).Poly({ 0.f, 0.36f, -0.4f, -0.12f, 0.4f, -0.12f }).Seg(0.f, -0.6f, 0.f, -0.12f, 0.12f).Seg(-0.62f, 0.58f, 0.62f, 0.58f, 0.055f).Seg(-0.56f, 0.34f, -0.38f, 0.44f, 0.04f).Seg(0.56f, 0.34f, 0.38f, 0.44f, 0.04f);
		Map.Add(TEXT("Mend")).Seg(0.f, -0.46f, 0.f, 0.46f, 0.16f).Seg(-0.46f, 0.f, 0.46f, 0.f, 0.16f);
		Map.Add(TEXT("Scream")).Circle(-0.48f, 0.f, 0.13f).Arc(-0.48f, 0.f, 0.36f, -42.f, 42.f, 0.055f).Arc(-0.48f, 0.f, 0.68f, -40.f, 40.f, 0.055f).Arc(-0.48f, 0.f, 1.0f, -36.f, 36.f, 0.055f);
		Map.Add(TEXT("Storm")).Arc(0.f, 0.f, 0.16f, 0.f, 250.f, 0.06f).Arc(0.f, 0.f, 0.4f, 120.f, 380.f, 0.06f).Arc(0.f, 0.f, 0.64f, 250.f, 480.f, 0.06f);
		Map.Add(TEXT("Barrier")).Poly({ 0.f, -0.66f, 0.52f, -0.44f, 0.52f, 0.04f, 0.f, 0.66f, -0.52f, 0.04f, -0.52f, -0.44f })
			.Poly({ 0.f, -0.48f, 0.37f, -0.32f, 0.37f, 0.f, 0.f, 0.46f, -0.37f, 0.f, -0.37f, -0.32f }, true).Circle(0.f, -0.04f, 0.14f);
		Map.Add(TEXT("Lock")).Poly({ -0.42f, -0.06f, 0.42f, -0.06f, 0.42f, 0.6f, -0.42f, 0.6f }).Arc(0.f, -0.08f, 0.29f, 180.f, 360.f, 0.075f).Circle(0.f, 0.2f, 0.11f, true).Seg(0.f, 0.2f, 0.f, 0.42f, 0.05f, true);
		Map.Add(TEXT("Drain")).Poly({ 0.f, -0.66f, 0.36f, 0.06f, 0.4f, 0.3f, 0.26f, 0.54f, 0.f, 0.64f, -0.26f, 0.54f, -0.4f, 0.3f, -0.36f, 0.06f }).Arc(0.f, 0.26f, 0.2f, 20.f, 110.f, 0.045f);
		Map.Add(TEXT("Dread")).Arc(0.f, 0.62f, 0.9f, 228.f, 312.f, 0.055f).Arc(0.f, -0.62f, 0.9f, 48.f, 132.f, 0.055f).Circle(0.f, 0.f, 0.2f).Circle(0.f, 0.f, 0.08f, true);
		Map.Add(TEXT("Focus")).Ring(0.f, 0.f, 0.42f, 0.055f).Circle(0.f, 0.f, 0.1f).Seg(0.f, -0.68f, 0.f, -0.34f, 0.05f).Seg(0.f, 0.34f, 0.f, 0.68f, 0.05f).Seg(-0.68f, 0.f, -0.34f, 0.f, 0.05f).Seg(0.34f, 0.f, 0.68f, 0.f, 0.05f);
		Map.Add(TEXT("Echo")).Circle(0.f, 0.f, 0.13f).Ring(0.f, 0.f, 0.36f, 0.055f).Ring(0.f, 0.f, 0.62f, 0.04f);
		{
			FGlyph& G = Map.Add(TEXT("Aura"));
			G.Circle(0.f, 0.f, 0.22f);
			for (int32 i = 0; i < 8; ++i) { const FVector2f P = OnCircle(FVector2f::ZeroVector, 0.54f, i * 45.f + 22.5f); G.Circle(P.X, P.Y, 0.09f); }
		}
		Map.Add(TEXT("Veil")).Circle(-0.06f, 0.f, 0.56f).Circle(0.22f, -0.12f, 0.48f, true).Circle(0.34f, 0.34f, 0.07f).Circle(0.5f, 0.02f, 0.05f);
		Map.Add(TEXT("Turn")).Arc(0.f, 0.f, 0.48f, 200.f, 330.f, 0.06f).Poly({ 0.62f, -0.02f, 0.26f, -0.2f, 0.56f, -0.44f })
			.Arc(0.f, 0.f, 0.48f, 20.f, 150.f, 0.06f).Poly({ -0.62f, 0.02f, -0.26f, 0.2f, -0.56f, 0.44f });
		Map.Add(TEXT("Pet")).Circle(0.f, 0.26f, 0.29f).Circle(-0.44f, -0.06f, 0.13f).Circle(-0.17f, -0.38f, 0.14f).Circle(0.17f, -0.38f, 0.14f).Circle(0.44f, -0.06f, 0.13f);
		Map.Add(TEXT("Hush")).Ring(0.f, 0.f, 0.54f, 0.06f).Seg(-0.38f, -0.38f, 0.38f, 0.38f, 0.06f).Seg(-0.2f, 0.12f, 0.02f, 0.12f, 0.045f).Seg(0.06f, -0.14f, 0.22f, -0.14f, 0.045f);

		// ---- Inspirations, by name ----
		Map.Add(TEXT("Second Wind")).Circle(-0.26f, -0.2f, 0.3f).Circle(0.26f, -0.2f, 0.3f).Poly({ -0.54f, -0.06f, 0.54f, -0.06f, 0.f, 0.62f });
		Map.Add(TEXT("Clear Mind")).Poly({ 0.f, -0.68f, 0.16f, -0.16f, 0.68f, 0.f, 0.16f, 0.16f, 0.f, 0.68f, -0.16f, 0.16f, -0.68f, 0.f, -0.16f, -0.16f });
		Map.Add(TEXT("Surge")).Poly({ 0.f, -0.66f, -0.46f, -0.1f, -0.18f, -0.1f, -0.18f, 0.2f, 0.18f, 0.2f, 0.18f, -0.1f, 0.46f, -0.1f }).Seg(-0.18f, 0.4f, 0.18f, 0.4f, 0.055f).Seg(-0.18f, 0.6f, 0.18f, 0.6f, 0.055f);
		Map.Add(TEXT("Break Free")).Ring(-0.34f, 0.14f, 0.26f, 0.075f).Ring(0.34f, -0.14f, 0.26f, 0.075f).Seg(-0.08f, -0.46f, 0.02f, -0.24f, 0.04f).Seg(0.08f, 0.46f, -0.02f, 0.24f, 0.04f);
		{
			FGlyph& G = Map.Add(TEXT("Awaken"));
			G.Circle(0.f, 0.3f, 0.3f).Poly({ -0.7f, 0.3f, 0.7f, 0.3f, 0.7f, 0.9f, -0.7f, 0.9f }, true).Seg(-0.62f, 0.4f, 0.62f, 0.4f, 0.05f);
			for (int32 i = 0; i < 5; ++i) { const FVector2f A = OnCircle(FVector2f(0.f, 0.3f), 0.44f, 200.f + i * 35.f), B = OnCircle(FVector2f(0.f, 0.3f), 0.7f, 200.f + i * 35.f); G.Seg(A.X, A.Y, B.X, B.Y, 0.045f); }
		}
		Map.Add(TEXT("Purge")).Poly({ 0.f, -0.66f, 0.36f, 0.06f, 0.4f, 0.3f, 0.26f, 0.54f, 0.f, 0.64f, -0.26f, 0.54f, -0.4f, 0.3f, -0.36f, 0.06f }).Seg(-0.5f, -0.3f, 0.5f, 0.56f, 0.1f, true).Seg(-0.5f, -0.3f, 0.5f, 0.56f, 0.045f);
		Map.Add(TEXT("Lucky Break")).Circle(0.f, -0.34f, 0.24f).Circle(0.f, 0.14f, 0.24f).Circle(-0.26f, -0.1f, 0.24f).Circle(0.26f, -0.1f, 0.24f).Seg(0.04f, 0.3f, 0.2f, 0.64f, 0.045f);
		Map.Add(TEXT("Iron Hide")).Poly({ 0.f, -0.66f, 0.52f, -0.44f, 0.52f, 0.04f, 0.f, 0.66f, -0.52f, 0.04f, -0.52f, -0.44f }).Seg(0.f, -0.4f, 0.f, 0.36f, 0.035f, true).Seg(-0.32f, -0.14f, 0.32f, -0.14f, 0.035f, true);

		// ---- Temporary powers, by name ----
		Map.Add(TEXT("Shield Core")).Poly({ 0.f, -0.66f, 0.57f, -0.33f, 0.57f, 0.33f, 0.f, 0.66f, -0.57f, 0.33f, -0.57f, -0.33f }).Poly({ 0.f, -0.48f, 0.42f, -0.24f, 0.42f, 0.24f, 0.f, 0.48f, -0.42f, 0.24f, -0.42f, -0.24f }, true).Circle(0.f, 0.f, 0.2f);
		Map.Add(TEXT("Blast Charge")).Circle(-0.08f, 0.16f, 0.42f).Seg(0.16f, -0.2f, 0.36f, -0.46f, 0.06f).Seg(0.36f, -0.66f, 0.36f, -0.5f, 0.035f).Seg(0.5f, -0.6f, 0.4f, -0.5f, 0.035f).Seg(0.56f, -0.46f, 0.42f, -0.46f, 0.035f).Circle(-0.22f, 0.02f, 0.1f, true);

		// Anything without a picture of its own.
		Map.Add(TEXT("?")).Poly({ 0.f, -0.56f, 0.56f, 0.f, 0.f, 0.56f, -0.56f, 0.f }).Poly({ 0.f, -0.3f, 0.3f, 0.f, 0.f, 0.3f, -0.3f, 0.f }, true);
		return Map;
	}

	float RoundedBox(const FVector2f& P, float Half, float Radius)
	{
		const FVector2f Q(FMath::Abs(P.X) - Half + Radius, FMath::Abs(P.Y) - Half + Radius);
		return FVector2f(FMath::Max(Q.X, 0.f), FMath::Max(Q.Y, 0.f)).Size() + FMath::Min(FMath::Max(Q.X, Q.Y), 0.f) - Radius;
	}

	/** 1 well inside, 0 well outside, a pixel-wide ramp between. */
	float Cover(float Distance, float Pixel)
	{
		return FMath::Clamp(0.5f - Distance / Pixel, 0.f, 1.f);
	}

	UTexture2D* MakeTexture(int32 W, int32 H, TFunctionRef<FLinearColor(int32, int32)> Pixel)
	{
		UTexture2D* Texture = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
		if (!Texture || !Texture->GetPlatformData() || Texture->GetPlatformData()->Mips.Num() == 0) { return nullptr; }
		FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
		FColor* Data = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
		if (Data)
		{
			for (int32 Y = 0; Y < H; ++Y)
			{
				for (int32 X = 0; X < W; ++X) { Data[Y * W + X] = Pixel(X, Y).GetClamped().ToFColor(true); }
			}
		}
		Mip.BulkData.Unlock();
		Texture->SRGB = true;
		Texture->Filter = TF_Bilinear;
		Texture->AddressX = TA_Clamp;
		Texture->AddressY = TA_Clamp;
		Texture->NeverStream = true;
		Texture->UpdateResource();
		return Texture;
	}
}

bool PWHUDArt::HasGlyph(const FString& Glyph)
{
	return Glyph != TEXT("?") && Glyphs().Contains(Glyph);
}

TArray<FString> PWHUDArt::GetGlyphNames()
{
	TArray<FString> Names;
	Glyphs().GetKeys(Names);
	Names.Remove(TEXT("?"));
	return Names;
}

UTexture2D* PWHUDArt::MakeIcon(const FString& GlyphName, const FLinearColor& Color, int32 Pixels)
{
	const FGlyph* Found = Glyphs().Find(GlyphName);
	const FGlyph& Glyph = Found ? *Found : Glyphs().FindChecked(TEXT("?"));
	const float Px = 2.f / Pixels; // one pixel, in button units
	// The button's own colour, kept away from pure black and from washing out.
	const FLinearColor Hue = FLinearColor(FMath::Max(Color.R, 0.08f), FMath::Max(Color.G, 0.08f), FMath::Max(Color.B, 0.08f));
	const FLinearColor Ink = FMath::Lerp(FLinearColor::White, Hue, 0.12f);

	return MakeTexture(Pixels, Pixels, [&](int32 X, int32 Y)
	{
		const FVector2f P((X + 0.5f) * Px - 1.f, (Y + 0.5f) * Px - 1.f);
		const float Box = RoundedBox(P, 0.96f, 0.26f);
		const float Inside = Cover(Box, Px);
		if (Inside <= 0.f) { return FLinearColor(0.f, 0.f, 0.f, 0.f); }

		// Face: dark at the bottom, the power's colour towards the top, a soft light behind the glyph.
		const float V = (P.Y + 1.f) * 0.5f;
		FLinearColor C = FMath::Lerp(Hue * 0.42f, Hue * 0.07f, FMath::Pow(V, 0.8f));
		C += Hue * 0.18f * FMath::Exp(-P.SizeSquared() * 2.2f);
		// Gloss: a faint lighter sheet over the top half, ending on a curve.
		const float Sheen = Cover(P.Y + 0.12f - 0.22f * P.X * P.X, 0.5f) * 0.1f;
		C += FLinearColor(Sheen, Sheen, Sheen, 0.f);

		// The glyph: a glow in the button's colour, a soft dark edge for depth, then near-white ink lit from the top.
		const float D = Glyph.Distance(P * (1.f / 0.86f)) * 0.86f;
		C += Hue * 0.5f * FMath::Exp(-FMath::Max(D, 0.f) * 10.f);
		const float Shadow = Cover(Glyph.Distance((P - FVector2f(0.03f, 0.05f)) * (1.f / 0.86f)) * 0.86f, Px * 3.f) * 0.5f;
		C = FMath::Lerp(C, Hue * 0.04f, Shadow);
		C = FMath::Lerp(C, Ink * FMath::Lerp(1.f, 0.78f, V), Cover(D, Px));

		// Rim: a bright bevel just inside the edge, darker towards the bottom.
		const float Rim = Cover(FMath::Abs(Box + 0.05f) - 0.03f, Px);
		C = FMath::Lerp(C, FMath::Lerp(Hue * 1.15f + FLinearColor(0.1f, 0.1f, 0.1f), Hue * 0.45f, V), Rim * 0.85f);
		C.A = Inside;
		return C;
	});
}

UTexture2D* PWHUDArt::MakeFrame(int32 Pixels)
{
	const float Px = 2.f / Pixels;
	return MakeTexture(Pixels, Pixels, [&](int32 X, int32 Y)
	{
		// The button fills 0.8 of this picture, leaving room for the glow outside it.
		const FVector2f P(((X + 0.5f) * Px - 1.f) / 0.8f, ((Y + 0.5f) * Px - 1.f) / 0.8f);
		const float Box = RoundedBox(P, 0.96f, 0.26f);
		const float Line = Cover(FMath::Abs(Box) - 0.05f, Px / 0.8f);
		const float Glow = FMath::Exp(-FMath::Abs(Box) * 9.f) * 0.55f;
		return FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(FMath::Max(Line, Glow), 0.f, 1.f));
	});
}

UTexture2D* PWHUDArt::MakeBarFill()
{
	return MakeTexture(4, 32, [](int32 X, int32 Y)
	{
		const float V = (Y + 0.5f) / 32.f;
		// Lit from above: a bright band near the top, the plain colour through the middle, darker underneath.
		float L = FMath::Lerp(1.f, 0.62f, FMath::SmoothStep(0.25f, 1.f, V));
		L += 0.35f * FMath::Exp(-FMath::Square((V - 0.22f) / 0.12f));
		return FLinearColor(L, L, L, 1.f);
	});
}

UTexture2D* PWHUDArt::MakePanel(bool bEdge)
{
	const int32 Pixels = 48; // each corner is a third of it
	const float Px = 2.f / Pixels;
	return MakeTexture(Pixels, Pixels, [&](int32 X, int32 Y)
	{
		const float Box = RoundedBox(FVector2f((X + 0.5f) * Px - 1.f, (Y + 0.5f) * Px - 1.f), 0.98f, 0.6f);
		return FLinearColor(1.f, 1.f, 1.f, bEdge ? Cover(FMath::Abs(Box + 0.04f) - 0.035f, Px) : Cover(Box, Px));
	});
}

UTexture2D* PWHUDArt::MakeDisc(bool bRing)
{
	const int32 Pixels = 256;
	const float Px = 2.f / Pixels;
	return MakeTexture(Pixels, Pixels, [&](int32 X, int32 Y)
	{
		const float D = FVector2f((X + 0.5f) * Px - 1.f, (Y + 0.5f) * Px - 1.f).Size() - 0.98f;
		return FLinearColor(1.f, 1.f, 1.f, bRing ? Cover(FMath::Abs(D + 0.016f) - 0.012f, Px) : Cover(D, Px));
	});
}
