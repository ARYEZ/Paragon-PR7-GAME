#pragma once

#include "CoreMinimal.h"

class UTexture2D;

/**
 * The HUD's pictures, made in code when first needed (the asset packs ship no icon art, and this way nothing
 * has to be imported): one glyph per power and inspiration on a glossy button, a frame for button states
 * and a glossy fill for bars. Each is a small transient texture; the HUD keeps them alive.
 */
namespace PWHUDArt
{
	/** Is there a picture of its own for this glyph name (a power's short name, an inspiration's name)? */
	bool HasGlyph(const FString& Glyph);

	/** Every glyph name, for the icon sheet. */
	TArray<FString> GetGlyphNames();

	/** A button with the glyph on it, in the given colour. Unknown glyphs get a plain diamond. */
	UTexture2D* MakeIcon(const FString& Glyph, const FLinearColor& Color, int32 Pixels);

	/** A white rounded frame with a soft glow, to be tinted: marks a button as active, queued, on auto... */
	UTexture2D* MakeFrame(int32 Pixels);

	/** A white top-lit gradient, to be tinted and stretched: the filled part of a bar. */
	UTexture2D* MakeBarFill();

	/** White shapes to be tinted: a rounded panel (cut in nine, so it stretches to any size) or its thin edge... */
	UTexture2D* MakePanel(bool bEdge);

	/** ...and a filled disc or a thin ring. */
	UTexture2D* MakeDisc(bool bRing);
}
