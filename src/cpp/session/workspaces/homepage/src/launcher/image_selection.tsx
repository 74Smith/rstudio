import React, { useCallback, useContext, useEffect, useMemo, useState } from "react"
import { LauncherContext } from "./launcher_context"
import type { Cluster, LaunchSpec } from "@/lib/api/launcher_types"
import {
  Select,
  SelectTrigger,
  SelectValue,
  SelectContent,
  SelectGroup,
  SelectItem,
  SelectLabel
} from "@/components/ui/select"
import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import { Label } from "@/components/ui/label"
import { cn, isDefined } from "@/lib/utils"
import type { Workbench } from "@/lib/workbenches"

export interface ImageSelectionProps {
  cluster: Cluster
  workbench?: Workbench
  disabled?: boolean
}

export function ImageSelection({ cluster, disabled, workbench }: ImageSelectionProps) {
  const id = "rstudio_label_image"

  const launcherClient = useContext(LauncherContext)

  /* image chosen by order of precedence */
  const [image, setImage] = useState(launcherClient.getImage())

  /* user-selected images */
  const lastUsedImage = launcherClient.getLastUsedImage(cluster.name)
  const [sessionImage, setSessionImage] = useState(launcherClient.session?.launch_parameters?.container_image)
  const [customImage, setCustomImage] = useState(image)

  /* api-constrained image */
  const [defaultImage, setDefaultImage] = useState(launcherClient.getDefaultImage())

  const availableImages = useMemo(() => {
    return launcherClient.getAvailableImages(cluster, workbench ?? launcherClient.workbench)
  }, [cluster, launcherClient, workbench])

  const [showCustom, setShowCustom] = useState(!availableImages.length)
  const [showImage, setShowImage] = useState(!!launcherClient.getImage())

  const images = useMemo(() => {
    if (!cluster.supportsContainers) {
      return []
    }

    const result = new Set<string>()

    const isAvailable = (image: string) => {
      return cluster.allowUnknownImages ?? availableImages.find((img) => img.image === image)
    }
    const addImage = (image?: string) => {
      if (!image) {
        return
      }
      if (!isAvailable(image)) {
        return
      }
      result.add(image)
    }

    addImage(sessionImage)
    addImage(lastUsedImage)
    addImage(defaultImage)

    for (const image of availableImages) {
      result.add(image.image)
    }

    if (customImage && !result.has(customImage)) {
      addImage(customImage)
    }

    return Array.from(result).sort((a, b) => a.localeCompare(b))
  }, [customImage, sessionImage, lastUsedImage, defaultImage, availableImages, cluster])

  const imageGroups = useMemo((): [string, string[]][] => {
    const groups = new Map<string, Set<string>>()

    const getPrefix = (str: string) => str.split("/").slice(0, -1).join("/") || "Other"
    const addImage = (image: string) => {
      const prefix = getPrefix(image)
      const existingImages = groups.get(prefix) ?? new Set()
      existingImages.add(image)
      groups.set(prefix, existingImages)
    }

    for (const image of images) {
      // it just works - Todd Howard
      addImage(image)
    }

    // take out the 'Other' group (if it's there) and append to last
    // position after sorting the array
    const other = groups.get("Other")
    groups.delete("Other")

    const result: [string, string[]][] = Array.from(groups.entries())
      .sort(([a], [b]) => a.localeCompare(b))
      .map(([group, images]) => [group, Array.from(images)])

    if (other) {
      result.push(["Other", Array.from(other)])
    }

    return result
  }, [images])

  // create a short map of full images-names to a set of identification tags based for which
  // priority image it matches
  // any of these three images could be the same image, and may be tagged with all three tags
  // always process these images in the same order
  const priorityImageTags = useMemo(() => {
    const typeMap = new Map<string, string[]>()
    const types = ["Session", "Last-used", "Default"]
    for (const [t, image] of [sessionImage, lastUsedImage, defaultImage].entries()) {
      if (!image) {
        continue
      }
      if (!images.includes(image)) {
        continue
      }
      const typeSet = typeMap.get(image) ?? []
      const type = types[t]
      typeSet.push(type)
      typeMap.set(image, typeSet)
    }
    return typeMap
  }, [sessionImage, lastUsedImage, defaultImage, images])

  useEffect(() => {
    const onSpecUpdated = (spec: Partial<LaunchSpec>) => {
      setSessionImage(launcherClient.session?.launch_parameters?.container_image)
      if (typeof spec.container_image === "string") {
        setImage(launcherClient.getImage())
      }
      setShowImage(!!launcherClient.getImage())
    }

    launcherClient.on("spec-updated", onSpecUpdated)

    return () => {
      launcherClient.off("spec-updated", onSpecUpdated)
    }
  }, [launcherClient])

  useEffect(() => {
    const onWorkbenchUpdated = () => {
      setDefaultImage(launcherClient.getDefaultImage())
      setShowImage(!!launcherClient.getImage())
    }

    setDefaultImage(launcherClient.getDefaultImage())
    setShowImage(!!launcherClient.getImage())

    launcherClient.on("set-workbench", onWorkbenchUpdated)

    return () => {
      launcherClient.off("set-workbench", onWorkbenchUpdated)
    }
  }, [cluster, launcherClient])

  const emptyGroupTitle = imageGroups.length === 1 ? "Available images" : "Other"

  const onInput = (value: string) => {
    launcherClient.setImage(value)
  }

  const onCustomInput = (evt: React.ChangeEvent<HTMLInputElement>) => {
    setCustomImage(evt.currentTarget.value)
    launcherClient.setImage(evt.currentTarget.value)
  }

  const onShowInput = useCallback(
    (ref: HTMLInputElement | null) => {
      if (!showCustom) {
        return
      }
      ref?.focus()
    },
    [showCustom]
  )

  return !showImage ? null : (
    <>
      <Label htmlFor={id} className="mb-2">
        Image
      </Label>
      {!(images.length && !disabled) ? (
        <Input disabled value={image ?? "Default"} />
      ) : (
        <div className="flex items-center">
          {showCustom ? (
            <>
              <Label htmlFor={id} className="edit-field center bi bi-pencil-fill flex" />
              <Input
                id={id}
                ref={onShowInput}
                className="custom-image"
                defaultValue={customImage}
                onBlur={onCustomInput}
              />
            </>
          ) : (
            <Select value={image} onValueChange={onInput}>
              <SelectTrigger id={id} className="w-0 flex-1 basis-0">
                <SelectValue placeholder="Select image" />
              </SelectTrigger>
              <SelectContent>
                {imageGroups.map(([group, images]) => (
                  <SelectGroup key={group || emptyGroupTitle}>
                    <SelectLabel>{group || emptyGroupTitle}</SelectLabel>
                    {images.filter(isDefined).map((img) => (
                      <SelectItem
                        key={img}
                        value={img}
                        className="[&>span]:flex [&>span]:max-w-[calc(100vw-8rem)] [&>span]:overflow-hidden"
                      >
                        <p className="flex-1 truncate">{img.split("/").slice(-1)[0]}</p>
                        {priorityImageTags.has(img) &&
                          (priorityImageTags.get(img) ?? []).map((type) => (
                            <div
                              className={cn(
                                "rounded-sm bg-posit-blue px-2 py-[0.2rem] text-xs text-white high-c:text-black",
                                type === "Last-used" && "bg-posit-orange text-black",
                                type === "Session" && "bg-posit-teal text-black"
                              )}
                              key={type}
                            >
                              {type}
                            </div>
                          ))}
                      </SelectItem>
                    ))}
                  </SelectGroup>
                ))}
              </SelectContent>
            </Select>
          )}
          {cluster.allowUnknownImages && (
            <Button
              className="w-min-[8ch] ml-1"
              onClick={() => {
                if (!showCustom) {
                  setCustomImage(image)
                }
                setShowCustom(!showCustom)
              }}
            >
              {showCustom ? "Presets" : "Edit"}
            </Button>
          )}
        </div>
      )}
    </>
  )
}
