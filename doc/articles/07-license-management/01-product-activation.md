## Product Activation

### Activation Basics

When RStudio Server is first installed on a system it operates in evaluation mode for a period of time and then subsequently requires activation for continued use. To determine the current license status of your system you can use the following command:

```bash
$ sudo rstudio-server license-manager status
```

After purchasing a license to RStudio Server you'll receive a product key that can be used to activate the license on a given system. You can perform the activation as follows:

```bash
$ sudo rstudio-server license-manager activate <product-key>
$ sudo rstudio-server restart
```

Note that you need to restart the server in order for licensing changes to take effect.

If you want to move your license of RStudio Server to another system you should first deactivate it on the system you are moving from. For example:

```bash
$ sudo rstudio-server license-manager deactivate
```

### Virtual Machines

By default RStudio Server cannot be activated on virtual machines (this is because virtual machines confound the hardware signature used by the underlying activation mechanism). However, it is possible to activate on a virtual machine by contacting RStudio customer support and requesting that your product key allow VM activations.

