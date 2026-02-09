import React, { useCallback, useMemo, useState } from "react"
import { CircleAlertIcon } from "lucide-react"
import { useLauncherStore } from "./launcher_store"
import { getAvailableImages, getDefaultImage } from "./utils"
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
import type { ZodCluster, ZodGetInfoResult } from "@/lib/api/launcher_schemas"
import { Tooltip, TooltipContent, TooltipProvider, TooltipTrigger } from "@/components/ui/tooltip"
import type { Workbench } from "@/lib/workbenches"
import { Pencil } from "@/components/icons/pencil"

export interface ImageSelectionProps {
  image: string
  onSetImage: (image?: string) => void
  launcherInfo: ZodGetInfoResult
  workbench: Workbench
  cluster: ZodCluster
  disabled?: boolean
}

export function ImageSelection({
  image,
  onSetImage,
  launcherInfo: info,
  workbench,
  cluster,
  disabled
}: ImageSelectionProps) {
  const id = "rstudio_label_image"

  /* image chosen by order of precedence */

  /* user-selected images */
  const lastUsedImage = useLauncherStore((state) => state.lastUsedImages)[cluster.name]
  const sessionImage = useLauncherStore((state) => state.session?.launch_parameters?.container_image)

  /* api-constrained image */
  const defaultImage = getDefaultImage(info, workbench, cluster)

  const availableImageSet = useMemo(() => {
    const availableImages = new Set(getAvailableImages(workbench, cluster).map((img) => img.image))
    // always add the default image to the available set (if it exists)
    if (defaultImage) {
      availableImages.add(defaultImage)
    }
    return availableImages
  }, [workbench, cluster, defaultImage])

  const [showCustom, setShowCustom] = useState(!availableImageSet.size && cluster.allowUnknownImages)
  const [customImage, setCustomImage] = useState("")

  const showImage = !!image || availableImageSet.size > 0 || cluster.allowUnknownImages

  const images = useMemo(() => {
    const result = new Set<string>()

    if (!cluster.supportsContainers) {
      return result
    }

    const isAvailable = (image: string) => {
      return cluster.allowUnknownImages || availableImageSet.has(image)
    }

    const addImage = (image?: string) => {
      if (!image || !isAvailable(image)) {
        return
      }
      result.add(image)
    }

    addImage(sessionImage)
    addImage(lastUsedImage)
    addImage(defaultImage)

    for (const image of availableImageSet.values()) {
      result.add(image)
    }

    addImage(image)

    return result
  }, [image, sessionImage, lastUsedImage, defaultImage, availableImageSet, cluster])

  const imagesWithCustom = useMemo(() => {
    const result = new Set(images)
    if (!cluster.supportsContainers) {
      return result
    }
    if (!cluster.allowUnknownImages && !availableImageSet.has(customImage)) {
      return result
    }
    if (!customImage) {
      return result
    }

    result.add(customImage)
    return result
  }, [cluster, availableImageSet, images, customImage])

  const imageGroups = useMemo((): [string, string[]][] => {
    const groups = new Map<string, Set<string>>()

    const getPrefix = (str: string) => str.split("/").slice(0, -1).join("/") || "Other"
    const addImage = (image: string) => {
      const prefix = getPrefix(image)
      const existingImages = groups.get(prefix) ?? new Set()
      existingImages.add(image)
      groups.set(prefix, existingImages)
    }

    for (const image of imagesWithCustom) {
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
  }, [imagesWithCustom])

  // create a short map of full images-names to a set of identification tags based for which
  // priority image it matches
  // any of these three images could be the same image, and may be tagged with all three tags
  // always process these images in the same order
  const priorityImageTags = useMemo(() => {
    const typeMap = new Map<string, string[]>()
    const types = ["Session", "Last-used", "Default"]
    for (const [t, image] of [sessionImage, lastUsedImage, defaultImage].entries()) {
      if (!image || !images.has(image)) {
        continue
      }
      const typeSet = typeMap.get(image) ?? []
      const type = types[t]
      typeSet.push(type)
      typeMap.set(image, typeSet)
    }
    return typeMap
  }, [sessionImage, lastUsedImage, defaultImage, images])

  const emptyGroupTitle = imageGroups.length === 1 ? "Available images" : "Other"

  const onInput = (value: string) => {
    onSetImage(value)
  }

  const onCustomInput = (evt: React.ChangeEvent<HTMLInputElement>) => {
    setCustomImage(images.has(evt.currentTarget.value) ? "" : evt.currentTarget.value)
    onSetImage(evt.currentTarget.value)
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
    <div>
      <Label className="mb-2" htmlFor={id}>
        Image
      </Label>
      {disabled ? (
        <Input disabled value={image} readOnly />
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
            <TooltipProvider>
              <Select value={image} onValueChange={onInput}>
                <SelectTrigger id={id} className="w-0 flex-1 basis-0">
                  <SelectValue placeholder="Select image" />
                </SelectTrigger>
                <SelectContent>
                  {imageGroups.map(([group, imgs]) => (
                    <SelectGroup key={group || emptyGroupTitle}>
                      <SelectLabel>{group || emptyGroupTitle}</SelectLabel>
                      {imgs.filter(isDefined).map((img) => (
                        <SelectItem
                          key={img}
                          value={img}
                          className="[&>span]:flex [&>span]:max-w-[calc(100vw-8rem)] [&>span]:overflow-hidden"
                        >
                          <p className="flex-1 truncate">{img.split("/").slice(-1)[0]}</p>
                          {!availableImageSet.has(img) &&
                            img !== defaultImage &&
                            img !== customImage &&
                            cluster.allowUnknownImages && (
                              <Tooltip>
                                <TooltipTrigger aria-label="Unknown image warning">
                                  <CircleAlertIcon className="size-4" />
                                </TooltipTrigger>
                                <TooltipContent>
                                  <p>
                                    Cluster allows any image value, but this image is not in the list of cluster-defined
                                    images.
                                  </p>
                                  <p>It may have been selected from another workbench or cluster.</p>
                                </TooltipContent>
                              </Tooltip>
                            )}
                          {img === customImage && <Pencil className="size-6" />}
                          {priorityImageTags.has(img) &&
                            (priorityImageTags.get(img) ?? []).map((type) => (
                              <div
                                className={cn(
                                  "rounded-sm bg-primary px-2 py-[0.2rem] text-xs text-primary-foreground high-c:text-black",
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
            </TooltipProvider>
          )}
          {cluster.allowUnknownImages && availableImageSet.size > 0 && (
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
    </div>
  )
}
