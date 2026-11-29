/**
 * How to play: the first-run loop in plain language, on every input.
 * No engineering vocabulary and no key bindings the game has not shipped.
 *
 * @see ../../../../docs/concepts/web.md
 * @see ../../../../docs/concepts/ux.md
 */

import { PlayCta } from "@/components/PlayCta";
import { SiteCopy } from "@/content/site";

const STEPS = [
  [SiteCopy.stepStart, SiteCopy.stepStartHow],
  [SiteCopy.stepPlace, SiteCopy.stepPlaceHow],
  [SiteCopy.stepConnect, SiteCopy.stepConnectHow],
  [SiteCopy.stepWatch, SiteCopy.stepWatchHow],
  [SiteCopy.stepUndo, SiteCopy.stepUndoHow],
] as const;

export function HowToPlayPage() {
  return (
    <div className="page">
      <h1 className="page__title">{SiteCopy.howToPlay}</h1>
      <p className="page__lede">{SiteCopy.howToPlayLead}</p>
      <dl className="steps">
        {STEPS.map(([term, description]) => (
          <div key={term} className="steps__row paper">
            <dt>{term}</dt>
            <dd>{description}</dd>
          </div>
        ))}
      </dl>
      <p className="page__body">{SiteCopy.howToPlayNote}</p>
      <PlayCta />
    </div>
  );
}
