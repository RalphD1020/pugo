import { render, screen, within } from "@testing-library/react";
import { describe, expect, it } from "vitest";
import {
  SiteCopy,
  SiteLoop,
  SiteMascot,
  SiteName,
  SitePath,
} from "@/content/site";
import { HomePage } from "./HomePage";

describe("HomePage", () => {
  it("leads with Pugo and one primary Play action", () => {
    render(<HomePage />);
    expect(
      screen.getByRole("heading", { level: 1, name: SiteName }),
    ).toBeInTheDocument();
    expect(screen.getByText(SiteCopy.tagline)).toBeInTheDocument();
    expect(
      screen.getByRole("link", { name: SiteCopy.playCta }),
    ).toHaveAttribute("href", SitePath.play);
    expect(
      screen.getByRole("link", { name: SiteCopy.howToPlay }),
    ).toHaveAttribute("href", SitePath.howToPlay);
  });

  it("shows the mascot with a description, not decoration", () => {
    render(<HomePage />);
    const mascot = screen.getByRole("img", { name: SiteCopy.mascotAlt });
    expect(mascot.getAttribute("src")).toContain(
      encodeURIComponent(SiteMascot.src),
    );
    expect(screen.getByText(SiteCopy.mascotCaption)).toBeInTheDocument();
  });

  it("walks the product loop in order", () => {
    render(<HomePage />);
    const loop = screen.getByRole("region", { name: SiteCopy.loopTitle });
    const names = within(loop)
      .getAllByRole("heading", { level: 3 })
      .map((heading) => heading.textContent);
    expect(names).toEqual([
      "Arrange",
      "Connect",
      "Decorate",
      "Preview",
      "Watch",
      "Collect",
    ]);
    expect(within(loop).getAllByRole("listitem")).toHaveLength(SiteLoop.length);
  });

  it("lists Discord and Patreon as announced stubs under their own heading", () => {
    render(<HomePage />);
    const community = screen.getByRole("region", { name: SiteCopy.community });
    expect(
      within(community).getByRole("button", {
        name: `${SiteCopy.discord}. ${SiteCopy.comingLater}`,
      }),
    ).toHaveAttribute("aria-disabled", "true");
    expect(
      within(community).getByRole("button", {
        name: `${SiteCopy.patreon}. ${SiteCopy.comingLater}`,
      }),
    ).toHaveAttribute("aria-disabled", "true");
  });
});
