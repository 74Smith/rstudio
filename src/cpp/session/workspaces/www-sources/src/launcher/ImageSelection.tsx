import React, { useContext, useEffect, useMemo, useState } from 'react';
import { LauncherContext } from './LauncherProvider';
import { Image } from './LauncherModel';

export interface ImageSelectionProps {
  image: string
  defaultImage?: string
  images: Image[]
  allowUnknownImages?: boolean
  disabled?: boolean
}

export function ImageSelection({
  image: propImage,
  defaultImage,
  images,
  allowUnknownImages,
  disabled
}: ImageSelectionProps) {

  const id = 'rstudio_label_image';

  const launcherClient = useContext(LauncherContext);

  const [ showCustom, setShowCustom ] = useState(false);
  const [ image, setImage ] = useState(propImage);
  const [ customImage, setCustomImage ] = useState(image);

  useEffect(() => {
    if (propImage) {
      setImage(propImage);
    } else {
      setImage(images[0]?.image);
    }
  }, [ images, propImage ]);

  const imageGroups = useMemo(() => {
    const groups = new Map<string, Image[]>();
    
    // put the custom image in the list if it's not already there
    if (customImage && !images.find(img => img.image === customImage)) {
      const prefix = customImage.split('/').slice(0, -1).join('/') || 'Other';
      groups.set(prefix, [ { image: customImage, workbenches: {} } ]);
    }

    for (const image of images) {
      // it just works - Todd Howard
      const prefix = image.image.split('/').slice(0, -1).join('/') || 'Other';
      let existingImages = groups.get(prefix);
      if (!existingImages) {
        existingImages = [];
        groups.set(prefix, existingImages);
      }
      existingImages.push(image);
    }

    // take out the 'Other' group (if it's there) and append to last
    // position after sorting the array
    const other = groups.get('Other');
    groups.delete('Other');

    const result = Array.from(groups.entries()).sort((a, b) => {
      return a[0].localeCompare(b[0]);
    });

    if (other) { result.push([ 'Other', other ]); }

    return result;
  }, [ customImage, images ]);

  const emptyGroupTitle = imageGroups.length === 1 ? 'Available images' : 'Other';

  const onInput = (evt: React.ChangeEvent<HTMLSelectElement>) => {
    launcherClient.updateLaunchSpec({ container_image: evt.currentTarget.value });
  };

  const onCustomInput = (evt: React.ChangeEvent<HTMLInputElement>) => {
    setCustomImage(evt.currentTarget.value);
    launcherClient.updateLaunchSpec({ container_image: evt.currentTarget.value });
  };

  return (
    <>
      <label htmlFor={ id }>Image</label> 
      { !!disabled ?
        <div className="input disabled">
          { image }
        </div>
        :
        <div className="flex center">
          { showCustom ? 
            <>
              <label htmlFor={ id } className="edit-field flex center bi bi-pencil-fill" />
              <input 
                id={ id }
                className="custom-image" 
                value={ customImage }
                onChange={ onCustomInput }
              />
            </>
            :
            <select
              id={ id }
              value={ image }
              onInput={ onInput }
              style={ { flex: 1 } }
            >
              {
                imageGroups.map(([ group, images ]) => 
                  <optgroup key={ group || emptyGroupTitle } label={ group || emptyGroupTitle }>
                    {
                      images.map(image => 
                        <option key={ image.image } value={ image.image }>
                          { image.image.split('/').slice(-1)[0] + `${image.image === defaultImage ? ' (default)' : ''}` }
                        </option>
                      )
                    }
                  </optgroup>
                )
              }
            </select>
          }
          {
            allowUnknownImages &&
             <button 
               type="button" 
               className="btn-secondary"
               style={ { minWidth: '8ch', marginLeft: '0.2em' } } 
               onClick={ () => { 
                 if (!showCustom) { setCustomImage(image); }
                 setShowCustom(!showCustom); 
               } }
             >
               { showCustom ? 'Presets' : 'Edit' }
             </button>
          }
        </div>
      }
    </>
  );

}
