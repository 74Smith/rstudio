import type { Meta, StoryObj } from "@storybook/react-vite"
import { Toaster, toast as sonnerToast } from "sonner"
import { toast } from "./toast"
import { Button } from "@/components/ui/button"
import { log } from "@/lib/logging"

const delay = (ms: number) => new Promise((resolve) => setTimeout(resolve, ms))

const meta = {
  title: "Toasts",
  component: Button,
  parameters: {
    layout: "centered"
  },
  decorators: [
    (Story) => (
      <div>
        <Story />
        <Toaster />
      </div>
    )
  ],
  args: {
    children: "Show Toast"
  }
} satisfies Meta<typeof Button>

export default meta
type Story = StoryObj<typeof meta>

export const Default: Story = {
  args: {
    className: "cursor-pointer",
    onClick: async () => {
      let dismissed = false

      // Show a toast with a button to cancel the session
      const id = toast(
        {
          title: "Starting Session",
          description: (
            <>
              <span className="inline-block">Session will open when ready.</span>
              <span className="mt-2 inline-block">Press `ESCAPE` or click "Cancel" to remain on this page.</span>
            </>
          ),
          button: {
            label: "Cancel",
            onClick: () => void 0
          }
        },
        {
          duration: Infinity,
          onDismiss: () => {
            dismissed = true
          }
        }
      )

      // Pretend to wait for the session to start
      await delay(1_000)

      // If the toast was not dismissed, we can proceed with starting the session
      // eslint-disable-next-line @typescript-eslint/no-unnecessary-condition
      if (!dismissed) {
        sonnerToast.dismiss(id)
        log.debug("Joining session...")
      } else {
        log.debug("Auto-join cancelled by user.")
        // do nothing
      }
    }
  }
}
