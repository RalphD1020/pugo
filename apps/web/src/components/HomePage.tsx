/**
 * Landing page: Pugo and one primary action (Play Pugo) on a paper card, the
 * product loop in order, and the community stubs.
 *
 * @see ../../../../docs/concepts/web.md
 * @see ../../../../docs/concepts/ux.md
 */

import Image from "next/image";
import Link from "next/link";
import { CommunityCtas } from "@/components/CommunityCtas";
import { PlayCta } from "@/components/PlayCta";
import { getRuntimeConfig } from "@/config/runtimeConfig";
import {
  SiteCopy,
  SiteLoop,
  SiteMascot,
  SiteName,
  SitePath,
} from "@/content/site";

export function HomePage() {
  const { community, support, publicPlay } = getRuntimeConfig();
  return (
    <div className="home">
      <section className="hero paper" aria-labelledby="hero-title">
        <figure className="hero__mascot">
          <Image
            src={SiteMascot.src}
            width={SiteMascot.width}
            height={SiteMascot.height}
            alt={SiteCopy.mascotAlt}
            priority
          />
          <figcaption>{SiteCopy.mascotCaption}</figcaption>
        </figure>
        <div className="hero__copy">
          <h1 id="hero-title" className="hero__title">
            {SiteName}
          </h1>
          <p className="hero__tagline">{SiteCopy.tagline}</p>
          <p className="page__lede">{SiteCopy.homeLead}</p>
          <div className="hero__actions">
            <PlayCta />
            <Link className="secondary-button" href={SitePath.howToPlay}>
              {SiteCopy.howToPlay}
            </Link>
          </div>
        </div>
      </section>
      <section className="section" aria-labelledby="loop-heading">
        <h2 id="loop-heading" className="section-title">
          {SiteCopy.loopTitle}
        </h2>
        <ol className="loop">
          {SiteLoop.map((step) => (
            <li key={step.name} className="loop__step paper">
              <h3 className="loop__name">{step.name}</h3>
              <p className="loop__body">{step.body}</p>
            </li>
          ))}
        </ol>
      </section>
      <CommunityCtas
        community={community}
        support={support}
        itch={publicPlay}
      />
    </div>
  );
}
